#!/usr/bin/env python
"""Merge queue: agents submit finished branches, the coordinator (or a background loop) lands them.

  tools/queue.sh submit <branch> [--note "..."] [--expect-drops FILE] [--after DEP[,DEP]] [--allow-exe-diff]
                 any agent, any worktree; records commit, time, note
                 REFUSED (here and again by land.py) if any commit in integration..branch adds a build artifact, a file
                 under build/ or ghidra_proj*/, or a file over 1 MB, even if a later commit removes it (artifactcheck.py)
                 --after: hold the entry PENDING until DEP (tag, branch or queue id) has LANDED. Honoured only by
                 runners started from this version on; an older running runner ignores it
                 --expect-drops: FILE committed on the branch lists correct-over-percent drops (tools/expected_drops.py);
                 check e reports those as INFO, fails on unlisted ones; accepted drops go to tools/repair_ledger.tsv
                 --allow-exe-diff: land even if the whole exe is no longer byte-identical (land.py fails it otherwise)
  tools/queue.sh status [--all|--failed]           pending / running / recent results (default: open + last 15)
  tools/queue.sh run [--once] [--push] [--ship-every N] [--loop SEC] [--no-ship] [--no-build]
  tools/queue.sh retry <id|branch>                 put a FAILED entry back in the queue (a new submit also works)
  tools/queue.sh cancel <id|branch>
  tools/queue.sh stranded [--gains]                worker src/ commits that never reached integration (--gains: claimed
                 score above build/reccmp.json; re-measure before porting, it may be a removed device)
  tools/queue.sh front <id|branch>                 move a PENDING entry to the front (lowest seq; works with any runner)

`run` (one runner at a time; lock with heartbeat and stale takeover) takes PENDING entries oldest first and
runs `tools/land.py <commit>` on the integrator worktree (default ../lr2-wt/integrator or $LR2_INTEGRATOR),
serialised per worktree by land.py's own lock. land.py merges, regenerates src/stubs_auto.cpp, runs the
precheck + build + regression gate; on conflict / regression / precheck FAIL the integration tree is left
untouched and the entry is marked FAILED with the short reason; the runner continues with the next entry.
When the queue drains (or after every N successful lands with --ship-every N) `tools/ship.py HEAD` verifies
the integration tip with a clean build; --push also pushes it. --once handles a single entry and does not
ship. --loop SEC keeps polling every SEC seconds instead of exiting when the queue is empty (the ship then
happens whenever it drains). --no-ship never ships. LR2_SHIP_CMD replaces the ship command (testing).
While the queue is idle the runner also runs `tools/wtclean.py --apply` at most once per 24 h (last run in
notes/landq/wtclean_state.json; it keeps live workers, queued tags and recently modified trees; an error there
never stops the runner).
Idempotent: submitting the same branch@commit twice is a no-op; a newer commit of a still-PENDING branch
supersedes the old entry. A runner that died mid-land is recovered at the next start (a half-done merge is
aborted, a landed-but-unrecorded entry is marked LANDED, otherwise the entry goes back to PENDING).

State: $LR2_SHARED/notes/landq/ (override: LR2_LANDQ): e/<id>.json one file per submission, ledger.md one
line per finished entry (the coordinator only needs `grep FAILED notes/landq/ledger.md`), log-<id>.txt per
land, runner.lock.

Class facts (cls1): when an entry finishes, <notes>/scripts/classfacts.py files the "## CLASS facts" block of
 into / (LANDED: every line; FAILED / CANCELLED: NEG lines only, marked "not
landed"), commits just those files in the notes repo and pushes. Time-boxed and wrapped: it can never fail a land;
the outcome is a "classfacts:" ledger line (+ log-classfacts-<id>.txt). submit warns when a branch changes src/ and
its notes have no such block. LR2_NOTES overrides <notes> (default $LR2_SHARED/notes).

Runner control (auto1; read by runners started from this version on - a runner keeps the code it was started with):
  notes/landq/STOP          the runner exits cleanly after the current entry (and removes the file)
  notes/landq/config.json   re-read every loop: {"ship_every": N (0 = only when drained), "no_ship": false,
                            "priority": ["w/ctools", "w/guard*", "tools-only"]}  PENDING entries whose branch matches
                            a pattern (fnmatch) go first, in pattern order, oldest first within a pattern;
                            "tools-only" = the branch's own diff touches only tools/, docs/ and *.md files.
Shipping is safe to repeat: tools/ship.py skips a commit ships.json already has as verified (and pushed), so the
runner's drain-ship and the tools/shipwatch.py sidecar never verify the same commit twice. With land gating
(tools/land.py) the integrator worktree is on a detached candidate during a land; submit/recover read the
branch ref (refs/heads/integration), not HEAD, and recover() restores the branch after a killed land.
"""
import fnmatch
import json
import os
import re
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import artifactcheck

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEARTBEAT_S = 15
STALE_S = 120


from lr2common import shared_root  # the one copy (lr2common.py; was local, sco36)
SHARED = shared_root()
QDIR = os.environ.get('LR2_LANDQ') or os.path.join(SHARED, 'notes', 'landq')
EDIR = os.path.join(QDIR, 'e')
LEDGER = os.path.join(QDIR, 'ledger.md')
LOCK = os.path.join(QDIR, 'runner.lock')
STOP = os.path.join(QDIR, 'STOP')
STATE = os.path.join(QDIR, 'runner_state.json')   # survives the runner: last loop heartbeat + how it ended
WTCLEAN_STATE = os.path.join(QDIR, 'wtclean_state.json')   # last wtclean --apply run (at most once per 24 h)
WTCLEAN_EVERY_S = 24 * 3600
CONFIG = os.path.join(QDIR, 'config.json')
MARKER = 'LR2_LAND_CANDIDATE'   # written by tools/land.py while a land runs on a detached candidate


def integrator():
    return os.environ.get('LR2_INTEGRATOR') or os.path.join(os.path.dirname(SHARED), 'lr2-wt', 'integrator')


import lr2common  # the shared helpers (sco36)


def git(*a, cwd=None):
    return lr2common.git_rc(*a, cwd=cwd or SHARED)
def land_marker(integ):
    gd = git('rev-parse', '--absolute-git-dir', cwd=integ)[1]
    p = os.path.join(gd, MARKER) if gd else ''
    try:
        return json.load(open(p))
    except Exception:
        return None


def target_ref(integ):
    """The integration branch of the integrator worktree: HEAD when attached; during a gated land (detached candidate)
    the branch named in land.py's marker. Never the candidate itself."""
    if git('symbolic-ref', '-q', 'HEAD', cwd=integ)[0] == 0:
        return 'HEAD'
    m = land_marker(integ)
    return 'refs/heads/' + m['target'] if m and m.get('target') else 'HEAD'


def now():
    return time.strftime('%Y-%m-%d %H:%M:%S')


def load_all():
    os.makedirs(EDIR, exist_ok=True)
    out = []
    for n in sorted(os.listdir(EDIR)):
        if n.endswith('.json'):
            try:
                out.append(json.load(open(os.path.join(EDIR, n))))
            except Exception:
                pass
    return out


def save(e):
    p = os.path.join(EDIR, e['id'] + '.json')
    tmp = p + '.tmp%d' % os.getpid()
    with open(tmp, 'w') as f:
        json.dump(e, f, indent=1)
    os.replace(tmp, p)


def ledger(line):
    os.makedirs(QDIR, exist_ok=True)
    with open(LEDGER, 'a') as f:
        f.write('- %s %s\n' % (now(), line))


# ------------------------------------------------------------------------------------------ class facts

def notes_dir():
    return os.environ.get('LR2_NOTES') or os.path.join(SHARED, 'notes')


def tag_of(branch):
    return re.sub(r'^(refs/heads/)?(w/)?', '', branch)


def git_retry(cmd, cwd, out, seconds, paths, tries=6):
    """git add / commit in the shared notes repo: other workers commit there too, so .git/index.lock is often held for a
    moment (the 2026-12-09 06:47 lint2 harvest lost its commit that way). Retry with a pause; if a concurrent commit
    already swept the paths in (clean afterwards) count that as done. True = done."""
    for i in range(tries):
        if timed(cmd, cwd, out, seconds) == 0:
            return True
        if i < tries - 1:
            time.sleep(2 + 2 * i)
        st = subprocess.run(['git', 'status', '--porcelain', '--'] + paths, cwd=cwd, capture_output=True, text=True)
        if st.returncode == 0 and not st.stdout.strip() and cmd[1] == 'commit':
            out.write('# paths already committed by a concurrent commit\n')
            return True
    return False


def timed(cmd, cwd, out, seconds):
    """run with output to a file (a pipe held by a grandchild would defeat the timeout); returns the exit code"""
    env = dict(os.environ, GIT_TERMINAL_PROMPT='0', GCM_INTERACTIVE='never')
    out.write('$ %s\n' % ' '.join(cmd))
    out.flush()
    return subprocess.run(cmd, cwd=cwd, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                          timeout=seconds, env=env).returncode


def harvest_facts(e):
    """File the entry's class facts and commit + push them in the notes repo. Never raises."""
    try:
        notes = notes_dir()
        script = os.path.join(notes, 'scripts', 'classfacts.py')
        if not os.path.exists(script):
            return
        tag, qid = tag_of(e['branch']), e['id'][-6:]
        log = os.path.join(QDIR, 'log-classfacts-%s.txt' % qid)
        source = 'q%s %s %s' % (qid, e['commit'][:7], now()[:10])
        cmd = [sys.executable, script, 'harvest', '--tag', tag, '--source', source, '--root', notes]
        if e['status'] != 'LANDED':
            cmd.append('--neg-only')
        with open(log, 'w') as out:
            rc = timed(cmd, notes, out, 90)
        text = open(log, errors='replace').read()
        m = re.search(r'^classfacts: (\d+ facts -> \d+ pages)', text, re.M)
        if rc or not m:
            ledger('classfacts: %s q%s: harvest FAILED (see %s)' % (tag, qid, os.path.basename(log)))
            return
        paths = re.findall(r'^changed: (.+?)\s*$', text, re.M)
        extra = ''
        if paths:
            with open(log, 'a') as out:
                if not git_retry(['git', 'add', '--'] + paths, notes, out, 30, paths):
                    ok = False
                else:
                    ok = git_retry(['git', 'commit', '-q', '-m', 'classfacts: %s q%s' % (tag, qid), '--'] + paths,
                                   notes, out, 30, paths)
                if not ok:
                    extra = ' (commit FAILED; files left in the notes tree)'
                else:
                    try:
                        pushed = timed(['git', 'push', '-q'], notes, out, 45) == 0
                    except subprocess.TimeoutExpired:
                        pushed = False
                    extra = '' if pushed else ' (push refused; commit left local)'
        ledger('classfacts: %s q%s: %s%s' % (tag, qid, m.group(1), extra))
    except Exception as ex:
        try:
            ledger('classfacts: %s: error %s' % (e.get('branch'), str(ex)[:200]))
        except Exception:
            print('queue: classfacts error %s' % ex, flush=True)


def facts_warning(branch, sha, integ):
    """submit-time nudge (never refuses): src/ changed but the worker notes carry no "## CLASS facts" block"""
    try:
        ref = target_ref(integ) if os.path.isdir(integ) else 'integration'
        cwd = integ if os.path.isdir(integ) else SHARED
        rc, mb, _ = git('merge-base', sha, ref, cwd=cwd)
        if rc:
            return
        files = git('diff', '--name-only', mb, sha, cwd=cwd)[1].splitlines()
        if not any(f.startswith('src/') and f.endswith(('.cpp', '.h')) and f != 'src/stubs_auto.cpp' for f in files):
            return
        path = os.path.join(notes_dir(), 'workers', tag_of(branch) + '.md')
        try:
            text = open(path, encoding='utf-8', errors='replace').read()
        except OSError:
            text = ''
        if not re.search(r'(?m)^## CLASS facts', text):
            print('queue: WARNING %s changes src/ but notes/workers/%s.md has no "## CLASS facts" block '
                  '(CLASS <Name>: <fact> lines; see worktree_brief.md "Finish"). Queued anyway; add it before the land.'
                  % (branch, tag_of(branch)))
    except Exception as ex:
        print('queue: class-facts check skipped (%s)' % ex)


def find(key):
    es = load_all()
    m = [e for e in es if e['id'] == key or e['id'].endswith(key)]
    if not m:
        m = [e for e in es if e['branch'] == key]
    return m[-1] if m else None


# ---------------------------------------------------------------------------------------- dependencies

def branch_of(dep):
    """'mdh3' or 'w/mdh3' -> 'w/mdh3'"""
    return dep if '/' in dep else 'w/' + dep


def dep_status(dep, es=None):
    """State of one dependency -> (state, why). dep: tag / branch, or a queue id ('816844', 'q816844', full id).
    state: LANDED | FAILED | CANCELLED | OPEN (queued, not landed) | NONE (never submitted) | UNKNOWN (no such id).
    The newest submission of the branch decides (a resubmit replaces an older FAILED / CANCELLED / SUPERSEDED one)."""
    es = load_all() if es is None else es
    m = re.fullmatch(r'q?(\d{6,})', dep)
    if m:
        hit = [e for e in es if e['id'] == m.group(1) or e['id'].endswith(m.group(1))]
        if not hit:
            return 'UNKNOWN', 'no queue entry with id %s' % m.group(1)
        first = max(hit, key=lambda e: int(e['id']))
        branch = first['branch']
        mine = [e for e in es if e['branch'] == branch and int(e['id']) >= int(first['id'])]
    else:
        branch = branch_of(dep)
        mine = [e for e in es if e['branch'] == branch]
    if mine:
        e = max(mine, key=lambda x: int(x['id']))
        why = '%s %s @ %s (queue %s)' % (e['status'], branch, e['commit'][:7], e['id'][-6:])
        return {'LANDED': 'LANDED', 'FAILED': 'FAILED', 'CANCELLED': 'CANCELLED'}.get(e['status'], 'OPEN'), why
    try:   # entry files gone: the ledger is the record
        if re.search(r'LANDED %s @ ' % re.escape(branch), open(LEDGER, errors='replace').read()):
            return 'LANDED', 'LANDED %s (ledger)' % branch
    except OSError:
        pass
    return 'NONE', '%s not submitted yet' % branch


def newest_entry(dep, es):
    """the newest queue entry of a dependency (tag / branch / queue id), or None"""
    m = re.fullmatch(r'q?(\d{6,})', dep)
    if m:
        hit = [e for e in es if e['id'] == m.group(1) or e['id'].endswith(m.group(1))]
        if not hit:
            return None
        branch = max(hit, key=lambda e: int(e['id']))['branch']
    else:
        branch = branch_of(dep)
    mine = [e for e in es if e['branch'] == branch]
    return max(mine, key=lambda x: int(x['id'])) if mine else None


def is_ancestor(a, b):
    return bool(a and b) and git('merge-base', '--is-ancestor', a, b)[0] == 0


def waiting_on(e, es):
    """the --after dependencies of an entry that have not LANDED, as 'dep: why' strings. shp2 (2026-12-09): a dependency
    whose newest entry's commit is already in this entry's commit is CARRIED - landing this entry lands it too - so it
    does not hold the entry (car3 / vel1 / g10r4 sat behind FAILED entries they carried)"""
    out = []
    for d in e.get('after') or []:
        state, why = dep_status(d, es)
        if state == 'LANDED':
            continue
        dep = newest_entry(d, es)
        if dep is not None and is_ancestor(dep.get('commit'), e.get('commit')):
            continue
        out.append('%s: %s' % (d, why))
    return out


def carried_entries(branch, sha, es):
    """the newest entry of every OTHER branch whose commit is in sha's history and that is FAILED or still open"""
    newest = {}
    for x in es:
        if x['branch'] != branch and (x['branch'] not in newest or int(x['id']) > int(newest[x['branch']]['id'])):
            newest[x['branch']] = x
    integ = integrator()
    ref, cwd = (target_ref(integ), integ) if os.path.isdir(integ) else ('integration', None)
    return sorted((x for x in newest.values() if x['status'] in ('FAILED', 'PENDING') and x['commit'] != sha
                   and is_ancestor(x['commit'], sha)
                   and git('merge-base', '--is-ancestor', x['commit'], ref, cwd=cwd)[0] != 0),   # not landed via another branch
                  key=lambda x: int(x['id']))


def branch_drop_files(sha, integ):
    """expected-drops files the branch adds or changes vs the integration base (its own + carried branches' lists);
    land.py reads the same set (land.branch_drop_files)"""
    ref = target_ref(integ) if os.path.isdir(integ) else 'integration'
    rc, mb, _ = git('merge-base', ref, sha, cwd=integ if os.path.isdir(integ) else None)
    if rc or not mb:
        return []
    out = git('diff', '--name-only', '--diff-filter=AM', mb, sha, '--', 'tools/expected_drops/')[1]
    return sorted(f for f in out.splitlines() if f.endswith('.tsv'))


# --------------------------------------------------------------------------------------------- submit

def cmd_submit(a):
    note = ''
    if '--note' in a:
        i = a.index('--note')
        note = a[i + 1]
        a = a[:i] + a[i + 2:]
    xd = None
    if '--expect-drops' in a:
        i = a.index('--expect-drops')
        xd = a[i + 1]
        a = a[:i] + a[i + 2:]
    cancel_carried = '--cancel-carried' in a
    allow_exe = '--allow-exe-diff' in a
    a = [x for x in a if x not in ('--cancel-carried', '--allow-exe-diff')]
    after = []
    while '--after' in a:
        i = a.index('--after')
        after += [x for x in a[i + 1].split(',') if x]
        a = a[:i] + a[i + 2:]
    if len(a) != 1:
        print(__doc__)
        return 2
    branch = a[0]
    rc, sha, err = git('rev-parse', '--verify', '-q', branch + '^{commit}')
    if rc:
        print('queue: unknown branch %s' % branch)
        return 2
    if xd:
        # repo-relative path of a file committed on the branch (tools/expected_drops.py format)
        x = xd.replace('\\', '/')
        if os.path.isabs(xd) or re.match(r'^/?[A-Za-z]:?/', x):
            top = git('rev-parse', '--show-toplevel', cwd=os.getcwd())[1].replace('\\', '/')
            ax = os.path.abspath(xd).replace('\\', '/')
            x = os.path.relpath(ax, top).replace('\\', '/') if top else x
        x = re.sub(r'^(\./)+', '', x)
        rc2, txt, _ = git('show', '%s:%s' % (sha, x))
        if rc2:
            print('queue: --expect-drops %s is not committed on %s @ %s (commit it first)' % (x, branch, sha[:7]))
            return 2
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import expected_drops
        rows, errs = expected_drops.parse_text(txt)
        if errs or not rows:
            print('queue: --expect-drops %s: %s' % (x, '; '.join(errs) or 'no rows'))
            return 2
        xd = x
        print('queue: %d expected drop(s) listed in %s' % (len(rows), x))
    # warn about uncommitted work in the worktree that has this branch checked out
    rc, wl, _ = git('worktree', 'list', '--porcelain')
    cur = None
    for line in wl.splitlines():
        if line.startswith('worktree '):
            cur = line[9:]
        elif cur and line.strip() == 'branch refs/heads/' + branch.replace('refs/heads/', ''):
            st = git('status', '--porcelain', '--untracked-files=no', cwd=cur)[1]
            if st:
                print('queue: WARNING %s has uncommitted tracked changes; only the committed tip %s is queued' % (cur, sha[:7]))
    integ = integrator()
    if os.path.isdir(integ) and git('merge-base', '--is-ancestor', sha, target_ref(integ), cwd=integ)[0] == 0:
        print('queue: %s (%s) is already contained in the integration branch; nothing to land' % (branch, sha[:7]))
        return 0
    try:
        cwd, ref = (integ, target_ref(integ)) if os.path.isdir(integ) else (SHARED, 'integration')
        bad = artifactcheck.find(cwd, ref, sha)
    except RuntimeError as ex:
        print('queue: REFUSED %s: cannot check its history for build artifacts (%s)' % (branch, ex))
        return 2
    if bad:
        print('queue: ' + artifactcheck.message(bad, branch))
        return 2
    es = load_all()
    for d in after:
        state, why = dep_status(d, es)
        if state == 'UNKNOWN' or (state == 'NONE' and git('rev-parse', '--verify', '-q', 'refs/heads/' + branch_of(d))[0]):
            print('queue: --after %s: no such branch or queue entry (%s)' % (d, why))
            return 2
        if branch_of(d) == branch:
            print('queue: --after %s: an entry cannot wait for its own branch' % d)
            return 2
    for e in es:
        if e['branch'] == branch and e['commit'] == sha and e['status'] in ('PENDING', 'RUNNING', 'LANDED'):
            if allow_exe and e['status'] == 'PENDING' and not e.get('allow_exe_diff'):
                e['allow_exe_diff'] = True
                save(e)
            print('queue: already queued: %s @ %s (%s, id %s)' % (branch, sha[:7], e['status'], e['id'][-6:]))
            return 0
    # shp2: expected-drops files the branch brings are read by land.py even without --expect-drops
    auto = [f for f in branch_drop_files(sha, integ) if f != xd]
    if auto:
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import expected_drops
        n = 0
        for f in auto:
            rows, errs = expected_drops.parse_text(git('show', '%s:%s' % (sha, f))[1])
            if errs:
                print('queue: expected-drops file %s (on the branch): %s' % (f, '; '.join(errs)))
                return 2
            n += len(rows)
        print('queue: land.py will also accept the %d drop row(s) in %s (files this branch adds/changes)' % (n, ', '.join(auto)))
    # shp2: entries this branch carries (their commit is in its history) that FAILED or are still PENDING
    for c in carried_entries(branch, sha, es):
        if c['status'] == 'PENDING' and cancel_carried:
            c['status'], c['reason'] = 'CANCELLED', 'carried by %s @ %s' % (branch, sha[:7])
            save(c)
            print('queue: cancelled carried entry %s @ %s (q%s): it lands with this branch' % (c['branch'], c['commit'][:7], c['id'][-6:]))
        elif c['status'] == 'PENDING':
            print('queue: WARNING %s @ %s (q%s) is PENDING and its commit is in this branch: it would land twice / race. '
                  'Cancel it (tools/queue.sh cancel %s) or resubmit with --cancel-carried' % (c['branch'], c['commit'][:7], c['id'][-6:], c['id'][-6:]))
        else:
            print('queue: WARNING this branch carries %s @ %s (q%s), which FAILED: %s. This land re-runs it - fix the cause '
                  'here first and list its drops (its expected-drops file is read automatically)' % (
                      c['branch'], c['commit'][:7], c['id'][-6:], (c.get('reason') or '')[:120]))
    for d in after:
        dep = newest_entry(d, es)
        if dep is not None and dep_status(d, es)[0] != 'LANDED' and is_ancestor(dep.get('commit'), sha):
            print('queue: note: --after %s is carried by this branch (%s in its history); it will not hold the entry' % (d, dep['commit'][:7]))
    for e in es:
        if e['branch'] == branch and e['status'] == 'PENDING':
            e['status'], e['reason'] = 'SUPERSEDED', 'resubmitted at %s' % sha[:7]
            save(e)
    seq = time.time_ns()
    e = {'id': '%d' % (seq // 1000), 'seq': seq, 'branch': branch, 'commit': sha, 'time': now(), 'note': note,
         'status': 'PENDING', 'reason': '', 'from': os.path.basename(ROOT)}
    if xd:
        e['expect_drops'] = xd
    if after:
        e['after'] = after
    if allow_exe:
        e['allow_exe_diff'] = True
    save(e)
    facts_warning(branch, sha, integ)
    pos = len([x for x in es if x['status'] == 'PENDING' and x['branch'] != branch]) + 1
    print('queue: submitted %s @ %s (id %s, position %d). Check: tools/queue.sh status' % (branch, sha[:7], e['id'][-6:], pos))
    return 0


# ---------------------------------------------------------------------------------------------- status

def cmd_status(a):
    es = load_all()
    show = es
    if '--failed' in a:
        show = [e for e in es if e['status'] == 'FAILED']
    elif '--all' not in a:
        done = [e for e in es if e['status'] not in ('PENDING', 'RUNNING')][-15:]
        show = sorted([e for e in es if e['status'] in ('PENDING', 'RUNNING')] + done, key=lambda e: e['seq'])
    print(runner_line(sum(1 for e in es if e['status'] == 'PENDING')) + ('  [STOP requested]' if os.path.exists(STOP) else ''))
    try:
        sw = json.load(open(os.path.join(QDIR, 'shipwatch.lock', 'holder.json')))
        if time.time() - os.path.getmtime(os.path.join(QDIR, 'shipwatch.lock', 'holder.json')) < STALE_S:
            print('shipwatch: pid %s since %s' % (sw.get('pid'), sw.get('since')))
    except Exception:
        pass
    print('open: %d pending, %d running; failed: %d' % tuple(len([e for e in es if e['status'] == s]) for s in ('PENDING', 'RUNNING', 'FAILED')))
    for e in show:
        if e['status'] == 'PENDING' and e.get('after'):
            w = waiting_on(e, es)
            if w:
                print('  (next entry is held --after %s)' % '; '.join(w)[:200])
        print('  %-10s %s %-26s %s %s%s%s' % (e['status'], e['id'][-6:], e['branch'], e['commit'][:7], e['time'][5:16],
                                              ('  | ' + e['reason'][:150]) if e.get('reason') else '',
                                              ('  [%s]' % e['note'][:60]) if e.get('note') else ''))
    return 0


def cmd_retry(a):
    e = find(a[0]) if a else None
    if not e:
        print('queue: no such entry')
        return 2
    rc, sha, _ = git('rev-parse', '--verify', '-q', e['branch'] + '^{commit}')
    if not rc:
        e['commit'] = sha
    e['status'], e['reason'] = 'PENDING', ''
    save(e)
    print('queue: %s back in the queue @ %s' % (e['branch'], e['commit'][:7]))
    return 0


def cmd_front(a):
    e = find(a[0]) if a else None
    if e and e['status'] != 'PENDING':
        # find() returns the newest entry of a branch; prefer its PENDING one
        p = [x for x in load_all() if x['branch'] == e['branch'] and x['status'] == 'PENDING']
        e = p[-1] if p else e
    if not e or e['status'] != 'PENDING':
        print('queue: no such PENDING entry')
        return 2
    pend = [x for x in load_all() if x['status'] == 'PENDING' and x['id'] != e['id']]
    if pend and min(x['seq'] for x in pend) < e['seq']:
        e['seq'] = min(x['seq'] for x in pend) - 1
    e['fronted'] = now()
    save(e)
    print('queue: %s @ %s is now first in the queue (id %s)' % (e['branch'], e['commit'][:7], e['id'][-6:]))
    return 0


def cmd_cancel(a):
    e = find(a[0]) if a else None
    if not e or e['status'] != 'PENDING':
        print('queue: no such PENDING entry')
        return 2
    e['status'], e['reason'] = 'CANCELLED', 'cancelled'
    save(e)
    harvest_facts(e)
    return 0


# -------------------------------------------------------------------------------------------- runner

def pid_alive(pid):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import slots
    return slots.pid_alive(pid)


def lock_holder():
    p = os.path.join(LOCK, 'holder.json')
    try:
        h = json.load(open(p))
        if pid_alive(int(h['pid'])) and time.time() - os.path.getmtime(p) < STALE_S:
            return h
    except Exception:
        pass
    return None


def acquire():
    os.makedirs(QDIR, exist_ok=True)
    for _ in range(3):
        try:
            os.mkdir(LOCK)
        except FileExistsError:
            if lock_holder():
                return False
            try:   # stale (holder gone / frozen) or half-created: take over
                st = time.time() - os.path.getmtime(LOCK)
            except OSError:
                continue
            if not os.path.exists(os.path.join(LOCK, 'holder.json')) and st < 5:
                time.sleep(2)     # another runner is just creating it
                continue
            release()
            continue
        json.dump({'pid': os.getpid(), 'since': now()}, open(os.path.join(LOCK, 'holder.json'), 'w'))
        return True
    return False


def write_state(**kw):
    """runner_state.json: pid, since, last_loop (written every loop pass), what it was doing, how it ended. Never fatal."""
    try:
        try:
            st = json.load(open(STATE))
        except Exception:
            st = {}
        if 'pid' in kw and st.get('pid') != kw['pid']:
            st = {}
        st.update(kw)
        tmp = STATE + '.tmp%d' % os.getpid()
        json.dump(st, open(tmp, 'w'))
        os.replace(tmp, STATE)
    except Exception:
        pass


def runner_line(npending):
    """one status line: is a runner alive (lock holder + live pid + fresh heartbeat), or dead and since when"""
    h = lock_holder()
    try:
        st = json.load(open(STATE))
    except Exception:
        st = {}
    if h:
        try:
            hb = int(time.time() - os.path.getmtime(os.path.join(LOCK, 'holder.json')))
        except OSError:
            hb = -1
        return 'runner: ALIVE pid %s since %s; heartbeat %ds ago; last loop pass %s%s' % (
            h['pid'], h['since'], hb, st.get('last_loop', '?'), ('; ' + st['doing']) if st.get('doing') else '')
    ended = st.get('ended')
    how = ('exited (%s) at %s' % (st.get('exit', '?'), ended)) if ended else \
        'no clean exit recorded: killed, timed out (timeout NNN) or crashed'
    s_ = 'runner: DEAD / NOT RUNNING (last pid %s, last loop pass %s; %s)' % (st.get('pid', '?'), st.get('last_loop', 'never'), how)
    if npending:
        s_ += '\n        %d PENDING entr%s will not land until a runner is started: tools/queue.sh run --push --loop 180' % (
            npending, 'y' if npending == 1 else 'ies')
    return s_


def release():
    try:
        os.remove(os.path.join(LOCK, 'holder.json'))
    except OSError:
        pass
    try:
        os.rmdir(LOCK)
    except OSError:
        pass


def heartbeat(stop):
    p = os.path.join(LOCK, 'holder.json')
    while not stop.wait(HEARTBEAT_S):
        try:
            os.utime(p, None)
        except OSError:
            pass


def recover(integ):
    """After a runner crash RUNNING entries have no runner: restore the integration tree, then mark/requeue them."""
    gd = git('rev-parse', '--absolute-git-dir', cwd=integ)[1]
    m = land_marker(integ)
    if m and m.get('target') and not (m.get('pid') and pid_alive(int(m['pid']))):
        # a gated land was killed: the candidate was never published; discard it and check the branch out again
        if os.path.exists(os.path.join(gd, 'MERGE_HEAD')):
            git('merge', '--abort', cwd=integ)
        git('reset', '-q', '--hard', cwd=integ)
        git('checkout', '-q', '-f', m['target'], cwd=integ)
        try:
            os.remove(os.path.join(gd, MARKER))
        except OSError:
            pass
        print('queue: discarded the unfinished land candidate; %s checked out again' % m['target'])
    run = [e for e in load_all() if e['status'] == 'RUNNING']
    if not run:
        return
    if os.path.exists(os.path.join(gd, 'MERGE_HEAD')):
        git('merge', '--abort', cwd=integ)
    for e in run:
        head = git('rev-parse', 'HEAD', cwd=integ)[1]
        if git('merge-base', '--is-ancestor', e['commit'], 'HEAD', cwd=integ)[0] == 0:
            e['status'], e['reason'] = 'LANDED', 'recovered after runner crash (commit is in integration)'
            ledger('LANDED %s @ %s (recovered)' % (e['branch'], e['commit'][:7]))
        else:
            # a half-done land (merge committed, gate not finished): back to the head recorded before it started
            if e.get('orig') and head != e['orig'] and git('merge-base', '--is-ancestor', e['orig'], 'HEAD', cwd=integ)[0] == 0:
                git('reset', '--hard', e['orig'], cwd=integ)
            e['status'], e['reason'] = 'PENDING', 'requeued after runner crash'
        save(e)
        print('queue: recovered %s -> %s' % (e['branch'], e['status']))
        if e['status'] == 'LANDED':
            harvest_facts(e)


def run_cmd(cmd, log):
    with open(log, 'w') as f:
        return subprocess.call(cmd, stdout=f, stderr=subprocess.STDOUT)


def land_one(e, integ, nobuild):
    log = os.path.join(QDIR, 'log-%s.txt' % e['id'][-6:])
    write_state(pid=os.getpid(), last_loop=now(), doing='landing %s (%s)' % (e['id'][-6:], e['branch']))
    e['status'], e['orig'], e['started'] = 'RUNNING', git('rev-parse', 'HEAD', cwd=integ)[1], now()
    save(e)
    cmd = [sys.executable, os.path.join(ROOT, 'tools', 'land.py'), e['commit'], '--wt', integ, '--name', e['branch']]
    if nobuild:
        cmd.append('--no-build')
    if e.get('expect_drops'):
        cmd += ['--expect-drops', e['expect_drops']]
    if e.get('allow_exe_diff'):
        cmd.append('--allow-exe-diff')
    t0 = time.time()
    rc = run_cmd(cmd, log)
    text = open(log, errors='replace').read()
    m = re.findall(r'^LAND-RESULT: (.*)$', text, re.M)
    res = m[-1] if m else ('exit %d: %s' % (rc, ' '.join(text.split())[-200:]))
    e['elapsed_s'], e['finished'] = int(time.time() - t0), now()
    if rc == 0:
        e['status'], e['reason'] = 'LANDED', res
        e['landed_head'] = git('rev-parse', 'HEAD', cwd=integ)[1]
        ledger('LANDED %s @ %s -> %s (%ds) %s' % (e['branch'], e['commit'][:7], e['landed_head'][:7], e['elapsed_s'], res.replace('OK ', '')[:160]))
    else:
        e['status'], e['reason'] = 'FAILED', res[:400]
        ledger('FAILED %s @ %s: %s  (log %s)%s' % (e['branch'], e['commit'][:7], res[:300], os.path.basename(log),
                                                    ('  note: ' + e['note']) if e.get('note') else ''))
    save(e)
    print('queue: %s %s @ %s %s' % (e['status'], e['branch'], e['commit'][:7], e['reason'][:120]), flush=True)
    harvest_facts(e)
    return rc == 0


def ship(integ, push):
    sha = git('rev-parse', 'HEAD', cwd=integ)[1]
    c = os.environ.get('LR2_SHIP_CMD')
    cmd = c.split() + [sha] if c else [sys.executable, os.path.join(ROOT, 'tools', 'ship.py'), sha] + (['--push'] if push else [])
    log = os.path.join(QDIR, 'log-ship-%s.txt' % sha[:7])
    print('queue: ship %s%s ...' % (sha[:7], ' --push' if push else ''), flush=True)
    rc = run_cmd(cmd, log)
    tail = ' '.join(open(log, errors='replace').read().split())[-250:]
    ledger('SHIP %s %s%s' % (sha[:7], 'OK' if rc == 0 else 'FAILED: ' + tail, ' (pushed)' if rc == 0 and push else ''))
    print('queue: ship %s' % ('OK' if rc == 0 else 'FAILED (see %s)' % log), flush=True)
    return rc == 0


_cfg = {'mtime': None, 'data': {}}
_tools_only = {}


def config():
    """notes/landq/config.json, re-read when it changes; {} when missing or unreadable"""
    try:
        mt = os.path.getmtime(CONFIG)
    except OSError:
        return {}
    if mt != _cfg['mtime']:
        try:
            _cfg['data'] = json.load(open(CONFIG))
        except Exception as ex:
            print('queue: config.json unreadable (%s); ignored' % ex, flush=True)
            _cfg['data'] = {}
        _cfg['mtime'] = mt
    return _cfg['data'] if isinstance(_cfg['data'], dict) else {}


def tools_only(e, integ):
    key = e['commit']
    if key not in _tools_only:
        rc, mb, _ = git('merge-base', e['commit'], target_ref(integ), cwd=integ)
        rc2, files, _ = git('diff', '--name-only', mb, e['commit'], cwd=integ) if not rc else (1, '', '')
        fl = files.splitlines()
        _tools_only[key] = bool(fl) and not rc2 and all(
            f.startswith('tools/') or f.startswith('docs/') or f.endswith('.md') for f in fl)
    return _tools_only[key]


def pick(pend, integ, cfg):
    """next entry: config priority patterns first (in pattern order), then oldest seq"""
    pats = cfg.get('priority') or []

    def rank(e):
        for i, p in enumerate(pats):
            if (p == 'tools-only' and tools_only(e, integ)) or (p != 'tools-only' and fnmatch.fnmatchcase(e['branch'], p)):
                return i
        return len(pats)
    return min(pend, key=lambda x: (rank(x), x['seq']))


def stop_requested():
    if os.path.exists(STOP):
        try:
            os.remove(STOP)
        except OSError:
            pass
        ledger('RUNNER pid %d stopped by notes/landq/STOP' % os.getpid())
        print('queue: STOP file found; exiting', flush=True)
        return True
    return False


def maybe_wtclean(keep):
    """Run tools/wtclean.py --apply at most once per 24 h (WTCLEAN_STATE), only when the queue is idle.
    Cleans finished worktrees (live workers, queued tags and recent trees are kept by wtclean itself).
    Fail-safe: a wtclean error, crash or timeout is logged and never stops the runner."""
    try:
        try:
            st = json.load(open(WTCLEAN_STATE))
        except Exception:
            st = {}
        last = float(st.get('last_run') or 0)
        if time.time() - last < WTCLEAN_EVERY_S:
            return
        # record the attempt BEFORE running: a crash or timeout must not retry every loop pass
        st.update(last_run=time.time(), started=now())

        def save_st():
            tmp = WTCLEAN_STATE + '.tmp%d' % os.getpid()
            json.dump(st, open(tmp, 'w'))
            os.replace(tmp, WTCLEAN_STATE)

        save_st()
        log = os.path.join(QDIR, 'log-wtclean-%s.txt' % time.strftime('%Y%m%d-%H%M%S'))
        cmd = [sys.executable, os.path.join(ROOT, 'tools', 'wtclean.py'), '--apply']
        for p in keep:
            if p:
                cmd += ['--keep', p]
        with open(log, 'w') as out:
            rc = subprocess.run(cmd, stdout=out, stderr=subprocess.STDOUT, timeout=3600, cwd=ROOT).returncode
        text = open(log, errors='replace').read()
        m = re.search(r'^candidates (\d+)\s+remove (\d+)\s+kept (\d+)$', text, re.M)
        r = re.search(r'^removed (\d+)', text, re.M)
        if m and r:
            counts = 'candidates %s, removed %s, kept %s' % (m.group(1), r.group(1), m.group(3))
        else:
            counts = 'no counts (exit %d; see %s)' % (rc, os.path.basename(log))
        st.update(last=counts, rc=rc, finished=now())
        save_st()
        print('queue: wtclean %s' % counts, flush=True)
        ledger('WTCLEAN %s' % counts)
    except Exception as ex:
        print('queue: wtclean skipped (%s)' % str(ex)[:200], flush=True)


def cmd_run(a):
    once, push, nobuild, noship = ('--once' in a), ('--push' in a), ('--no-build' in a), ('--no-ship' in a)
    every = int(a[a.index('--ship-every') + 1]) if '--ship-every' in a else 0
    loop = float(a[a.index('--loop') + 1]) if '--loop' in a else 0
    integ = integrator()
    if not os.path.isdir(integ):
        print('queue: integrator worktree %s not found (LR2_INTEGRATOR)' % integ)
        return 2
    if not acquire():
        h = lock_holder()
        print('queue: another runner is active (pid %s since %s)' % (h and h['pid'], h and h['since']))
        return 3
    stop = threading.Event()
    threading.Thread(target=heartbeat, args=(stop,), daemon=True).start()
    since_ship = 0
    write_state(pid=os.getpid(), since=now(), last_loop=now(), doing='starting', ended=None, exit=None)
    why = 'killed or crashed'
    try:
        recover(integ)
        while True:
            if stop_requested():
                why = 'STOP file'
                break
            cfg = config()
            ev = int(cfg.get('ship_every', every) or 0)
            ns = noship or bool(cfg.get('no_ship'))
            es = load_all()
            pend = [e for e in es if e['status'] == 'PENDING' and not waiting_on(e, es)]   # --after entries are held
            write_state(pid=os.getpid(), last_loop=now(), doing='%d pending' % len(pend) if pend else 'queue empty, polling every %ds' % loop)
            if not pend:
                if since_ship and not ns:
                    ship(integ, push)
                    since_ship = 0
                if not any(x['status'] == 'RUNNING' for x in es):
                    maybe_wtclean([ROOT, integ])      # idle queue: at most one cleanup per 24 h
                if loop:
                    t_end = time.time() + loop
                    while time.time() < t_end and not os.path.exists(STOP):
                        time.sleep(min(5, max(0.1, t_end - time.time())))
                    continue
                why = 'queue empty'
                break
            e = pick(pend, integ, cfg)
            if land_one(e, integ, nobuild):
                since_ship += 1
                if ev and since_ship >= ev and not ns:
                    ship(integ, push)
                    since_ship = 0
            if once:
                why = '--once'
                break
    finally:
        stop.set()
        write_state(ended=now(), exit=why, doing='')
        release()
    return 0


def cmd_stranded(a):
    """Worker src/ commits that never reached integration (matched by author time + subject, so merged-and-rewritten
    history is not reported). Branches with an open queue entry are skipped. --gains: only commits whose message
    claims "0xADDR a->b" with b above that function's score in ./build/reccmp.json (run tools/cmp.sh first)."""
    have = set()
    for line in git('log', '--no-merges', '--format=%at%x09%s', 'integration')[1].splitlines():
        have.add(line)
        have.add(line.split('\t', 1)[1])
    es = sorted(load_all(), key=lambda e: e['seq'])
    last = {e['branch']: e['status'] for e in es}
    today = {}
    if '--gains' in a:
        for r in json.load(open(os.path.join('build', 'reccmp.json')))['data']:
            if r.get('type') == 1 and not r.get('effective'):
                today[int(r['address'], 16)] = r['matching'] * 100
    out = git('log', '--no-merges', '--source', '--format=%x01%h%x09%S%x09%at%x09%cs%x09%s%x02%b',
              '--branches=w/*', '--not', 'integration', '--', 'src')[1]
    n = 0
    for rec in out.split('\x01')[1:]:
        head, _, body = rec.partition('\x02')
        h, ref, at, date, subj = head.split('\t', 4)
        branch = ref.replace('refs/heads/', '')
        if at + '\t' + subj in have or subj in have or last.get(branch) in ('PENDING', 'RUNNING'):
            continue
        claims = ''
        if '--gains' in a:
            got = []
            for m in re.finditer(r'(0x[45][0-9a-f]{5})\b[^;\n]{0,60}?[\d.]+\s*%?\s*->\s*([\d.]+\d)', subj + '\n' + body):
                t = today.get(int(m.group(1), 16))
                if t is not None and t < 100 and float(m.group(2)) > t + 0.05:
                    got.append('%s %.2f<%s' % (m.group(1), t, m.group(2)))
            if not got:
                continue
            claims = ' [%s]' % ', '.join(sorted(set(got)))
        n += 1
        print('%s %s %-16s %-10s %s%s' % (h, date, branch, last.get(branch, 'never-sub'), subj[:80], claims))
    print('%d commits' % n)
    return 0


def main():
    a = sys.argv[1:]
    f = {'submit': cmd_submit, 'status': cmd_status, 'run': cmd_run, 'retry': cmd_retry, 'cancel': cmd_cancel,
         'front': cmd_front, 'stranded': cmd_stranded}.get(a[0]) if a else None
    if not f:
        print(__doc__)
        return 2
    return f(a[1:])


if __name__ == '__main__':
    sys.exit(main())
