#!/usr/bin/env python
"""Integrator helper: land a worker branch on `integration` when it merges cleanly and does not regress.

  tools/land.sh <branch|commit> [--wt DIR] [--no-build] [--name LABEL] [--expect-drops FILE] [--allow-exe-diff]
  tools/land.sh --check [--wt DIR] [--expect-drops FILE]   the fast checks on a worktree as it is (no merge)

FAST PATH (son451): the byte-identical exe is the proof. After the artifact check and the merge, build without reccmp
(LR2_NORECCMP=1 tools/cmp.sh), relink without /debug and compare SHA-256; then check that every annotated address of the
base is still annotated (removals listed in the expected drops are excused). Identical: that is the whole land (no fold
sync, pad re-solve, precheck, equiv, runtime smoke or reccmp; reccmp pairing and the "all at 100%" claim are checked by
tools/ship.py before anything is pushed). Not identical, build failed, --allow-exe-diff, LR2_LAND_FULL=1 or gating off:
the full gates below run.

--expect-drops FILE (hdr1): FILE is committed on the branch (tools/expected_drops.py has the format); check e drops of the
listed addresses become INFO, unlisted drops still fail; accepted drops go to tools/repair_ledger.tsv in the land commit.
sco13: a land with accepted drops also runs equiv.py on every listed score drop from 100 (DIFFERENT fails) and needs a hooked
race PASS when physics / collision code is involved (tools/race_units.tsv); tools/gate_waivers.tsv rows are never drops.
shp2: every tools/expected_drops/*.tsv the branch adds or changes vs the integration base is read too (with or without
the flag): a branch's own <tag>.tsv and the lists of the branches it carries.
sco30: EVERY land runs equiv.py on every changed function below 100% (precheck --equiv: no 8-function cap) and fails on a
DIFFERENT whose (address, class) is not judged in tools/equiv_known.txt, or on no result. LR2_LAND_NOEQUIV=1 turns it off.

FULL GATES. Works in the integrator worktree (default ../lr2-wt/integrator, branch integration; --wt or LR2_INTEGRATOR
selects another worktree, e.g. a scratch worktree for testing). Steps:
  1. refuse if the worktree has tracked modifications; remember ORIG = HEAD; run `precheck --static` (baseline)
  2. git merge <branch>: fast-forward or clean merge only. Any conflict -> `git merge --abort`, list the
     conflicted files and hunk counts, exit 2 ("needs the Opus integrator"); the tree is left untouched
  3. `precheck.sh --base ORIG`: static checks a-d,g, clean-incremental build (tools/cmp.sh regenerates
     src/stubs_auto.cpp through autostub.py), reccmp delta vs ORIG (check e: every function at 100% in ORIG
     must still be), new FAILs in a-d,g compared with the baseline
     A conflict in src/stubs_auto.cpp alone (generated file) is resolved automatically: ours is taken and the
     build regenerates it (never hand-merge it). Other conflicting files still abort as above.
  4. all good -> commit the regenerated stubs (amended into the merge commit, or a new commit after a
     fast-forward), print the delta, exit 0. Anything bad -> `git reset --hard ORIG`, print a short report, exit 1.
Nothing is ever pushed.
The WHOLE exe check: it is relinked without /debug (tools/liblink.py --nodebug, never
reusing an old output) and its SHA-256 compared with the original's. A mismatch fails the land with the number of
differing bytes; --allow-exe-diff (queue: submit --allow-exe-diff) reports it and lands anyway. A link that fails or an
unreadable original fails the land with or without the flag.
UNIT-COUNT-PADs belong to this script (son212): pad lines a branch changed are put back to integration's (also when they
conflict), and after a merge that changes a header or a padded unit `g10solve --system --resolve-pads` re-solves them;
the result goes into the land commit.
Before step 2, every commit being landed is checked for build artifacts / files over 1 MB (tools/artifactcheck.py):
"LAND-RESULT: ARTIFACT ..." (exit 1), nothing merged.

CANDIDATE GATING (auto1): steps 2-4 run on a DETACHED HEAD (the candidate) in the integrator worktree; the branch
that was checked out (integration) is not touched until everything passed, then it is fast-forwarded with a
compare-and-swap `git update-ref refs/heads/<branch> NEW ORIG` and checked out again. Nobody (agents merging
integration, `queue.sh submit`, the ship sidecar) ever sees an unverified merge, and a commit made to the branch
during a land is never reset away: the land fails with "LAND-RESULT: MOVED ..." instead (resubmit). HEAD is
re-attached on every exit (try/finally); a land that was killed leaves <git dir>/LR2_LAND_CANDIDATE, and the next
land.py (or queue runner start) aborts the half merge and checks the branch out again before doing anything.
Kill switch: the file notes/landq/NOGATE (or LR2_LAND_NOGATE=1) -> the old in-place behaviour (merge into the
branch, reset on failure). A final machine-readable line `LAND-DETAIL: {json}` carries the full problem lists
(the LAND-RESULT line is cut at 300 characters) for tools/shipwatch.py's auto-retry.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import json
import time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import artifactcheck   # loaded now: the integrator worktree changes under this process during a land
os.environ.setdefault("LR2_SLOT_CLASS", "verify")   # children (equiv.py) queue for CPU in the land class

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHARED = os.environ.get('LR2_SHARED', ROOT)
GEN = 'src/stubs_auto.cpp'
os.environ.setdefault('LR2_CPU_CLASS', 'verify')   # the precheck build of a land is top priority in the CPU budget


class Phases:
    """Phase timing of one land (perfB): `[LAND-TIME] <phase> <s>` lines as they finish, the precheck's own [TIME]
    stages, and at the end the slot waits of every child (tools/slots.py grant log via LR2_SLOTS_TRACE) plus one
    machine-readable `LAND-TIMES: {json}` line. Logging only."""

    def __init__(self):
        self.t0 = time.time()
        self.rows = []
        self.trace = None

    def __call__(self, name):
        return _Phase(self, name)

    def add(self, name, secs):
        self.rows.append((name, round(secs, 1)))
        print('[LAND-TIME] %-34s %7.1f s' % (name, secs), flush=True)

    def precheck_stages(self, out):
        for line in out.splitlines():
            if line.startswith('[TIME] '):
                print('[LAND-TIME]   precheck: ' + line[7:].strip(), flush=True)
                parts = line[7:].rsplit(None, 2)
                if len(parts) == 3 and parts[2] == 's':
                    try:
                        self.rows.append(('precheck: ' + parts[0].strip(), float(parts[1])))
                    except ValueError:
                        pass

    def slot_waits(self):
        """-> list of (kind, pool, cls, cpu, waited, held, cmd) from the trace file"""
        out = []
        try:
            for line in open(self.trace, errors='replace'):
                c = line.rstrip('\n').split('\t')
                if len(c) >= 12:
                    out.append(c)
        except (OSError, TypeError):
            pass
        return out

    def finish(self, result):
        rows = self.slot_waits()
        waited = sum(float(c[7] or 0) for c in rows if c[1] == 'G')
        held = sum(float(c[8] or 0) for c in rows if c[1] == 'R')
        for c in rows:
            if c[1] in ('G', 'T') and float(c[7] or 0) >= 1:
                print('[LAND-TIME]   slot wait %6.1f s  pool %s class %s cpu %s%s  %s' % (
                    float(c[7]), c[3], c[4], c[6], ' (stall watchdog)' if c[9] == '1' else '', c[11][:60]), flush=True)
        total = time.time() - self.t0
        print('[LAND-TIME] %-34s %7.1f s  (slot waits %.1f s, slots held %.1f s)' % ('TOTAL ' + result, total, waited, held), flush=True)
        print('LAND-TIMES: ' + json.dumps({'result': result, 'total': round(total, 1), 'slot_wait': round(waited, 1),
                                           'slot_held': round(held, 1), 'phases': self.rows}), flush=True)
        try:
            with open(os.path.join(landq_dir(), 'times.tsv'), 'a') as f:
                f.write('%s\t%s\t%.1f\t%.1f\t%s\n' % (time.strftime('%Y-%m-%dT%H:%M:%S'), result, total, waited,
                                                       json.dumps(self.rows)))
        except OSError:
            pass


class _Phase:
    def __init__(self, ph, name):
        self.ph, self.name = ph, name

    def __enter__(self):
        self.t = time.time()
        return self

    def __exit__(self, *a):
        self.ph.add(self.name, time.time() - self.t)


PH = Phases()


def sh(cmd, cwd, check=False):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors='replace')


import lr2common  # the shared helpers (sco36)


def git(wt, *a):
    return lr2common.git(*a, cwd=wt, check=False)
def precheck(wt, *args):
    # the target worktree's own precheck (precheck.sh builds in the tree its script lives in)
    script = os.path.join(wt, 'tools', 'precheck.sh')
    if not os.path.exists(script):
        script = os.path.join(ROOT, 'tools', 'precheck.sh')
    p = sh(['bash', script] + list(args), wt)
    return p.stdout + p.stderr


def parse(out):
    """-> {letter: (status, set of detail lines without line numbers)}"""
    res, cur = {}, None
    for line in out.splitlines():
        m = re.match(r'\[(PASS|FAIL|INFO)\]\s+(\w|data)\s', line)
        if m:
            cur = m.group(2)
            res[cur] = [m.group(1), set()]
        elif line.startswith('['):
            cur = None      # another check's line ([WARN] order, [FAIL] equiv ...): its details are not ours
        elif cur and line.startswith('       '):
            res[cur][1].add(re.sub(r':\d+', ':N', line.strip()))
    return res


def equiv_verdict(out):
    """sco30: precheck's `equiv` check (parse() above knows only the one-letter checks) -> (problems, note).
    Its detail lines are the unjudged DIFFERENT results, then OUT-PARAM OVERRUN warnings, then hand-judged ones."""
    problems, note = [], ''
    lines = out.splitlines()
    for i, line in enumerate(lines):
        m = re.match(r'\[(PASS|WARN|FAIL)\] equiv\s+(.*)', line)
        if not m:
            continue
        st, title = m.groups()
        n = re.match(r'equiv on (\d+) changed functions: (.*)', title)
        if n:
            note = 'equiv %s: %s' % (n.group(1), n.group(2)[:60])
        if st != 'FAIL':
            continue
        if 'produced no result' in title:   # sco29: fails closed
            problems.append('precheck equiv %s (a row equiv cannot finish needs a class=no-result line with the reason in '
                            'tools/equiv_known.txt)' % title)
            continue
        bad = []
        for d in lines[i + 1:]:
            if not d.startswith('       '):
                break
            if '[hand-judged ARTEFACT' not in d and ': OUT-PARAM OVERRUN: ' not in d:
                bad.append(d.strip())
        problems.append('equiv DIFFERENT on changed function(s) (read each; an artefact goes into tools/equiv_known.txt '
                        'with the reason): ' + (' / '.join(bad) or title)[:900])
    return problems, note


MARKER = 'LR2_LAND_CANDIDATE'


def git_dir(wt):
    return git(wt, 'rev-parse', '--absolute-git-dir')


def landq_dir():
    return os.environ.get('LR2_LANDQ') or os.path.join(SHARED, 'notes', 'landq')


def gating_on():
    return not (os.environ.get('LR2_LAND_NOGATE') or os.path.exists(os.path.join(landq_dir(), 'NOGATE')))


def reattach(wt, target):
    """Leave the worktree on `target` (the branch checked out before the land): abort a half merge, check it out."""
    if os.path.exists(os.path.join(git_dir(wt), 'MERGE_HEAD')):
        sh(['git', 'merge', '--abort'], wt)
    if git(wt, 'symbolic-ref', '-q', '--short', 'HEAD') != target:
        if sh(['git', 'checkout', '-q', target], wt).returncode:
            sh(['git', 'checkout', '-q', '-f', target], wt)
    try:
        os.remove(os.path.join(git_dir(wt), MARKER))
    except OSError:
        pass


def heal(wt):
    """A land that was killed mid-way (exit 143, crash) left the worktree on a detached candidate: restore the branch."""
    p = os.path.join(git_dir(wt), MARKER)
    if not os.path.exists(p):
        return
    try:
        m = json.load(open(p))
    except Exception:
        m = {}
    target = m.get('target')
    if not target:
        print('land: unreadable %s; leaving the worktree as it is' % p)
        return
    print('land: previous land (%s, pid %s) did not finish; discarding its candidate %s and checking out %s again' % (
        m.get('branch'), m.get('pid'), git(wt, 'rev-parse', '--short', 'HEAD'), target), flush=True)
    if os.path.exists(os.path.join(git_dir(wt), 'MERGE_HEAD')):
        sh(['git', 'merge', '--abort'], wt)
    sh(['git', 'reset', '-q', '--hard'], wt)
    reattach(wt, target)


def fold_sync(wt):
    """build the merged tree, run `icffold.py --members --apply`; -> list of the tracked files it changed (empty: in sync)"""
    cmp_sh = os.path.join(wt, 'tools', 'cmp.sh')
    fold = os.path.join(wt, 'tools', 'icffold.py')
    if not (os.path.exists(cmp_sh) and os.path.exists(fold)):
        return []
    before = set(git(wt, 'diff', '--name-only').splitlines())
    with PH('fold sync: build (cmp.sh)'):
        p = sh(['bash', '-c', 'source tools/env.sh && tools/cmp.sh >/dev/null 2>&1'], wt)
    built = not p.returncode
    if built:
        tree_after_build = git(wt, 'diff', 'HEAD', '--', '.', ':!' + GEN)
        with PH('fold sync: icffold --apply'):
            p = sh(['bash', '-c', 'source tools/env.sh && python tools/icffold.py --members --apply'], wt)
    if p.returncode:
        print('  icffold: skipped (%s)' % ((p.stdout + p.stderr).strip().splitlines() or ['failed'])[-1][:200])
        return []
    # perfB: icffold changed nothing -> build/ already holds exactly this tree; precheck can skip its own cmp.sh
    FOLD_STATE['built_clean'] = built and git(wt, 'diff', 'HEAD', '--', '.', ':!' + GEN) == tree_after_build
    return sorted(set(git(wt, 'diff', '--name-only').splitlines()) - before - {GEN})


FOLD_STATE = {'built_clean': False}

# perfB2: runtime smoke. Lands had no runtime check, so a hooked-race crash first showed at ship time (log-ship-85bbb13).
# A land whose merge changes code that runs in the game (RT_PATHS) runs `rtgate.sh --skip menu,builder,ours`: hook
# build + ONE fixed-step `statediff race --close` with every hook against the machine-wide cached zero-hook reference
# (race PASS, clean exit, no divergence earlier than tools/rtgate_baseline.json race_first_frame). It runs IN PARALLEL
# with the precheck when the precheck reuses the fold-sync build (the merged sources are final after fold_sync and
# nothing rewrites them); otherwise after the precheck (its cmp.sh regenerates src/stubs_auto.cpp). Exit 1 blocks the
# land; exit 2 (no verdict: harness trouble) and a timeout (LR2_LAND_RTSMOKE_TIMEOUT, 600 s; the process tree is ended
# by PID) are noted but do not. LR2_LAND_RTSMOKE=0 turns it off.
# (nd1) The smoke runs HEADLESS (rtgate.py DEFAULT_HEADLESS: null Direct3D 8, no display needed); RT_HEADLESS=0 in the
# runner's environment opts out to the real display.
RT_PATHS = ('src/', 'third_party/', 'hook/', 'cmake/', 'tools/sdkpatch.py', 'tools/hook_gen.py', 'tools/hook_build.sh')
RT_TIMEOUT = float(os.environ.get('LR2_LAND_RTSMOKE_TIMEOUT', '600'))


def rtsmoke_start(wt, orig):
    if os.environ.get('LR2_LAND_RTSMOKE', '1') == '0' or not os.path.exists(os.path.join(wt, 'tools', 'rtgate.py')):
        return None
    changed = git(wt, 'diff', '--name-only', orig, 'HEAD').splitlines()
    if not any(f.startswith(RT_PATHS) and f != GEN for f in changed):
        return None
    log = os.path.join(wt, 'build', 'land_rtsmoke.txt')
    os.makedirs(os.path.dirname(log), exist_ok=True)
    f = open(log, 'w')
    # launches in class verify (tools/rt.py LR2_RT_CLASS): the land's own launch is not held behind its own verify waiters
    p = subprocess.Popen(['bash', 'tools/rtgate.sh', '--skip', 'menu,builder,ours'], cwd=wt, stdout=f, stderr=subprocess.STDOUT,
                         env=dict(os.environ, LR2_SHARED=SHARED, LR2_RT_CLASS='verify'))
    print('  runtime smoke started (hooked race, in parallel with the precheck; %s)' % log, flush=True)
    return p, f, log, time.time()


def rtsmoke_finish(st):
    """-> (verdict word, detail lines). Waits for the gate (it must not outlive the tree it was built from)."""
    if st is None:
        return None, []
    p, f, log, t0 = st
    try:
        rc = p.wait(timeout=max(1, RT_TIMEOUT - (time.time() - t0)))
    except subprocess.TimeoutExpired:
        # our own child's whole tree, by PID (rtgate -> rt.py -> launcher -> game): it must not outlive the tree reset
        if os.name == 'nt':
            subprocess.run(['taskkill', '/T', '/F', '/PID', str(p.pid)], capture_output=True)
        else:
            p.kill()
        try:
            p.wait(timeout=60)
        except subprocess.TimeoutExpired:
            pass
        rc = None
    f.close()
    if rc is None:
        with open(log, 'a') as g:
            g.write('\nrtgate: land timeout after %d s: no verdict\n' % RT_TIMEOUT)
        rc = 2
    lines = open(log, errors='replace').read().splitlines()
    PH.add('runtime smoke (hooked race, parallel)', time.time() - t0)
    word = {0: 'PASS', 1: 'FAIL'}.get(rc, 'NO-VERDICT')
    return word, [l for l in lines if l.startswith(('rtgate:', '  - '))][-6:]


PAD_TSV = 'tools/header_pads.tsv'
PADS_ENV = 'LR2_PADS_OWNER'   # set for the land's own precheck: the pad lines in the candidate are this script's


def pad_helpers():
    import g10system
    return g10system


def show_bytes(wt, spec):
    p = subprocess.run(['git', 'show', spec], cwd=wt, capture_output=True)
    return None if p.returncode else p.stdout.decode('utf-8', 'surrogateescape')


def write_text(path, text):
    with open(path, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f:
        f.write(text)


def resolve_pad_conflicts(wt, files):
    """A conflicted file with pad lines (or header_pads.tsv): give base and theirs integration's pad lines and merge
    again. -> the files still conflicted (those resolved are staged)."""
    left = []
    for f in files:
        base, ours, theirs = (show_bytes(wt, ':%d:%s' % (n, f)) for n in (1, 2, 3))
        if None in (base, ours, theirs) or not (f == PAD_TSV or 'UNIT-COUNT-PAD:' in ours):
            left.append(f)
            continue
        g10 = pad_helpers()      # only when a pad file is involved (a tool copy without g10system.py still lands)
        fix = g10.restore_pad_rows if f == PAD_TSV else g10.restore_pad
        tmp = []
        for tag, text in (('ours', ours), ('base', fix(ours, base)), ('theirs', fix(ours, theirs))):
            tmp.append(os.path.join(git_dir(wt), 'land_pad_' + tag))
            write_text(tmp[-1], text)
        p = subprocess.run(['git', 'merge-file', '-p'] + tmp, cwd=wt, capture_output=True)
        for t in tmp:
            os.remove(t)
        if p.returncode:
            left.append(f)
            continue
        write_text(os.path.join(wt, f), p.stdout.decode('utf-8', 'surrogateescape'))
        sh(['git', 'add', f], wt)
        print('  %s: pad-line conflict resolved with integration\'s lines' % f, flush=True)
    return left


def resolve_pads(wt, orig):
    """after the merge, before the gate: integration's pad lines, then the re-solve -> (files to commit, note)"""
    if not os.path.exists(os.path.join(wt, 'tools', 'g10system.py')):
        return [], ''
    before = set(git(wt, 'diff', '--name-only').splitlines())
    changed = git(wt, 'diff', '--name-only', orig, 'HEAD').splitlines() + sorted(before)
    padded = []
    for f in git(wt, 'grep', '-l', 'UNIT-COUNT-PAD:', orig, '--', 'src/*.cpp').splitlines():
        padded.append(f.split(':', 1)[-1])
    if not padded:
        return [], ''
    g10 = pad_helpers()
    for f in padded + [PAD_TSV]:
        path = os.path.join(wt, f)
        ours = show_bytes(wt, '%s:%s' % (orig, f))
        if ours is None or f not in changed or not os.path.exists(path):
            continue
        with open(path, encoding='utf-8', errors='surrogateescape', newline='') as fh:
            merged = fh.read()
        if f == PAD_TSV:
            new = g10.restore_pad_rows(ours, merged)
        elif g10.pad_lines(merged) and g10.pad_lines(merged) != g10.pad_lines(ours):
            new = g10.restore_pad(ours, merged)
            print('  %s: the branch edited the UNIT-COUNT-PAD lines; integration\'s put back (the runner owns them)' % f)
        else:
            continue
        if new != merged:
            write_text(path, new)
    note = ''
    if padded and any(f in padded or (f.startswith('src/') and f.endswith('.h')) for f in changed):
        p = sh(['bash', '-c', 'source tools/env.sh && python tools/g10solve.py --system --resolve-pads'], wt)
        lines = [l for l in p.stdout.splitlines() if re.match(r'\S+\.cpp\s+(0x|SKIP)', l)]
        print(chr(10).join('  resolve-pads: ' + l for l in lines), flush=True)
        if p.returncode:
            note = 'pads NOT re-solved (g10solve exit %d)' % p.returncode
            print('  resolve-pads failed: %s' % (p.stdout + p.stderr)[-500:], flush=True)
        else:
            moved = ['%s %s->%s' % m for m in re.findall(r'^\S+\s+(0x[0-9a-f]+) pad (\d+) -> (\d+)', p.stdout, re.M)
                     if m[1] != m[2]]
            skipped = [l.split()[0] for l in lines if ' SKIP' in l]
            note = '; '.join(x for x in ('pads ' + ', '.join(moved) if moved else '',
                                         'pads SKIPPED ' + ', '.join(skipped) if skipped else '') if x)
    files = sorted(set(git(wt, 'diff', '--name-only').splitlines()) - before - {GEN})
    return files, note


def exe_check(wt):
    """relink wt's build without /debug and compare with the original -> (identical, text); identical is None when
    there is no verdict (link failed, original missing), which --allow-exe-diff does not excuse"""
    out = os.path.join(wt, 'build', 'nodebug', 'LEGORacers2.exe')
    original = os.path.join(SHARED, 'iso', 'install', 'LEGO Racers 2.exe')
    try:
        if os.path.exists(out):
            os.remove(out)      # liblink keeps an output newer than the /debug exe
        p = sh(['bash', '-c', 'source tools/env.sh && python tools/liblink.py --nodebug build'], wt)
        if p.returncode:
            return None, 'link without /debug failed: ' + (p.stdout + p.stderr).strip()[-600:]
        with open(out, 'rb') as f:
            ours = f.read()
        with open(original, 'rb') as f:
            theirs = f.read()
    except OSError as ex:
        return None, str(ex)
    sha, want = hashlib.sha256(ours).hexdigest(), hashlib.sha256(theirs).hexdigest()
    if sha == want:
        return True, 'exe identical'
    diff = [i for i, (a, b) in enumerate(zip(ours, theirs)) if a != b]
    n = len(diff) + abs(len(ours) - len(theirs))
    return False, 'exe DIFFERS from the original in %d bytes%s (size %d, original %d; SHA-256 %s)' % (
        n, ', first at file offset 0x%x' % diff[0] if diff else '', len(ours), len(theirs), sha[:16])


ANN_RE = r'// (FUNCTION|LIBRARY|SYNTHETIC|TEMPLATE|GLOBAL|STRING|VTABLE): LEGORACERS2 (0x[0-9a-fA-F]+)'


def annotations(wt, rev=None):
    """{(family, address)} annotated in src/ and third_party/ at rev (None: the working tree). The family is GLOBAL,
    STRING, VTABLE or code (FUNCTION / LIBRARY / SYNTHETIC / TEMPLATE; a FUNCTION turned STUB counts as removed)."""
    p = sh(['git', 'grep', '-h', '-E', ANN_RE] + ([rev] if rev else []) + ['--', 'src', 'third_party'], wt)
    if p.returncode > 1:
        raise RuntimeError('git grep failed: ' + p.stderr.strip()[-200:])
    return {(k if k in ('GLOBAL', 'STRING', 'VTABLE') else 'code', int(a, 16)) for k, a in re.findall(ANN_RE, p.stdout)}


def lost_annotations(wt, orig, head, excused):
    lost = sorted(annotations(wt, orig) - annotations(wt, head), key=lambda x: x[1])
    lost = ['%s 0x%x' % x for x in lost if x[1] not in excused]
    if not lost:
        return []
    return ['annotation(s) removed (%d; restore them, or list the address with a reason in tools/expected_drops/): %s' % (
        len(lost), ', '.join(lost[:20]))]


def light_check(wt):
    """build without reccmp + whole-exe hash -> (identical, text)"""
    with PH('build (cmp.sh, no reccmp)'):
        p = sh(['bash', '-c', 'source tools/env.sh && LR2_NORECCMP=1 tools/cmp.sh'], wt)
    if p.returncode:
        return None, 'build failed: ' + (p.stdout + p.stderr).strip()[-600:]
    with PH('whole-exe check (link --nodebug)'):
        return exe_check(wt)


def check_only(wt, path):
    """--check: the fast land checks on wt as it stands, against its merge base with integration"""
    onto = 'integration'
    if sh(['git', 'rev-parse', '--verify', '-q', onto], wt).returncode:
        onto = 'origin/main'   # a plain clone has no integration branch
    base = git(wt, 'merge-base', 'HEAD', onto)
    excused = set()
    if path:
        import expected_drops
        excused = set(expected_drops.load(os.path.join(wt, path))[0])
    for f in git(wt, 'diff', '--name-only', '--diff-filter=AM', base, '--', XD_DIR).splitlines():
        import expected_drops
        excused |= set(expected_drops.load(os.path.join(wt, f))[0])
    problems = lost_annotations(wt, base, None, excused)
    same, text = light_check(wt)
    print('  whole-exe check: ' + text)
    if not same:
        problems.append('exe not identical: a land of this runs the full gates (tools/precheck.sh --quick shows what broke)')
    for x in problems:
        print('  - ' + x)
    print('check %s (base %s)' % ('FAILED' if problems else 'OK', base[:7]))
    return 1 if problems else 0


def record_fixes(wt, orig, head, tag):
    """append the per-function fix records of this land to notes/fixledger/fixes.jsonl (tools/fixledger.py); never fails a land"""
    if os.environ.get('LR2_LAND_NOFIXLEDGER'):      # perfB2: replays/measurements of a land must not record fixes
        print('  fixledger: skipped (LR2_LAND_NOFIXLEDGER)')
        return
    try:
        script = os.path.join(ROOT, 'tools', 'fixledger.py')
        bj = os.path.join(SHARED, 'notes', 'reccmp_cache', orig + '.json')
        hj = os.path.join(SHARED, 'notes', 'reccmp_cache', head + '.json')
        if not (os.path.exists(script) and os.path.exists(bj) and os.path.exists(hj)):
            print('  fixledger: skipped (script or cached JSON missing)')
            return
        p = subprocess.run([sys.executable, script, '--land', orig, head, '--tag', tag, '--wt', wt],
                           capture_output=True, text=True, errors='replace', timeout=300)
        print('  ' + ((p.stdout or '') + (p.stderr or '')).strip().splitlines()[-1][:200] if (p.stdout or p.stderr).strip() else '  fixledger: no output')
    except Exception as ex:   # never fail a land for the dataset
        try:
            print('  fixledger: skipped (%r)' % (ex,))
        except Exception:
            pass


def main():
    a = sys.argv[1:]
    # sizecheck never failed in 168 lands (17-37 s each); ship.py runs it on every ship. LR2_LAND_SIZECHECK=1 restores it.
    if not os.environ.get('LR2_LAND_SIZECHECK'):
        os.environ['LR2_SKIP_SIZECHECK'] = '1'
    wt = os.environ.get('LR2_INTEGRATOR') or os.path.join(os.path.dirname(SHARED), 'lr2-wt', 'integrator')
    nobuild = '--no-build' in a
    if '--wt' in a:
        wt = a[a.index('--wt') + 1]
    name = a[a.index('--name') + 1] if '--name' in a else None
    if '--expect-drops' in a:
        EXPECT['path'] = a[a.index('--expect-drops') + 1]
    ALLOW['exe_diff'] = '--allow-exe-diff' in a
    if '--check' in a:
        if '--wt' not in a:
            wt = ROOT
        return check_only(os.path.abspath(wt), EXPECT['path'])
    args = [x for i, x in enumerate(a) if not x.startswith('--') and (i == 0 or a[i - 1] not in ('--wt', '--name', '--expect-drops'))]
    if not os.environ.get('LR2_LAND_LOCKED'):
        # one land per integrator worktree at a time (queue runner, hand-run land.sh, ...): slot pool land-<dir>
        pool = 'land-' + re.sub(r'\W', '_', os.path.basename(os.path.abspath(wt)))
        env = dict(os.environ, LR2_LAND_LOCKED='1')
        return subprocess.call([sys.executable, os.path.join(ROOT, 'tools', 'slots.py'), 'run', pool, '1', '--'] +
                               [sys.executable, os.path.abspath(__file__)] + a, env=env)
    if len(args) != 1:
        print(__doc__)
        return 2
    try:
        PH.trace = os.path.join(git_dir(wt), 'land_slots.tsv')
        if os.path.exists(PH.trace):
            os.remove(PH.trace)
        os.environ['LR2_SLOTS_TRACE'] = PH.trace
    except OSError:
        PH.trace = None
    heal(wt)
    target = git(wt, 'symbolic-ref', '-q', '--short', 'HEAD')
    gate = gating_on()
    if gate and not target:
        print('land: %s has a detached HEAD (no branch checked out) and no land marker; check the branch out first' % wt)
        return 2
    branch = args[0]
    if sh(['git', 'rev-parse', '--verify', '-q', branch + '^{commit}'], wt).returncode:
        print('land: unknown branch %s' % branch)
        return 2
    dirty = git(wt, 'status', '--porcelain', '--untracked-files=no').splitlines()
    if dirty and all(l[3:].strip().replace(chr(92), '/') == GEN for l in dirty):
        # only the generated stubs (a build that outlived a killed land rewrote them): every build regenerates the file
        sh(['git', 'checkout', '--', GEN], wt)
        print('land: discarded a leftover regenerated %s' % GEN, flush=True)
    if git(wt, 'status', '--porcelain', '--untracked-files=no'):
        print('land: %s has tracked modifications; commit or discard them first' % wt)
        return 2
    orig = git(wt, 'rev-parse', 'HEAD')
    head_name = target or git(wt, 'rev-parse', '--abbrev-ref', 'HEAD')
    if sh(['git', 'merge-base', '--is-ancestor', branch, 'HEAD'], wt).returncode == 0:
        print('land: %s is already contained in %s (%s)' % (branch, head_name, orig[:7]))
        return 0
    try:
        bad = artifactcheck.find(wt, orig, branch)
    except RuntimeError as ex:
        print('LAND-RESULT: ARTIFACT check could not run: %s' % ex)
        return 1
    if bad:
        print(artifactcheck.message(bad, name or branch))
        detail(kind='ARTIFACT', files=[list(h) for h in bad[:50]])
        print('LAND-RESULT: ARTIFACT ' + artifactcheck.summary(bad))
        return 1
    print('land %s into %s @ %s (%s)%s' % (branch, head_name, orig[:7], wt, ' on a detached candidate' if gate else ''), flush=True)
    # the fast path computes the static baseline only if it ends up running the full gates
    fast = gate and not (nobuild or ALLOW['exe_diff'] or os.environ.get('LR2_LAND_FULL')) and all(
        os.path.exists(os.path.join(wt, 'tools', f)) for f in ('cmp.sh', 'liblink.py'))
    before = None if fast else static_baseline(wt)
    if not gate:
        rc = land_steps(wt, branch, name, nobuild, orig, before, None)
        PH.finish({0: 'OK', 1: 'FAILED', 2: 'CONFLICT'}.get(rc, str(rc)))
        return rc
    with open(os.path.join(git_dir(wt), MARKER), 'w') as f:
        json.dump({'target': target, 'orig': orig, 'branch': name or branch, 'pid': os.getpid()}, f)
    sh(['git', 'checkout', '-q', '--detach'], wt)
    rc = 'ERROR'
    try:
        rc = land_steps(wt, branch, name, nobuild, orig, before, target)
        return rc
    finally:
        reattach(wt, target)
        PH.finish({0: 'OK', 1: 'FAILED', 2: 'CONFLICT'}.get(rc, str(rc)))


def static_baseline(wt):
    with PH('static baseline (precheck --static)'):
        return parse(precheck(wt, '--static'))


def detail(**kw):
    print('LAND-DETAIL: ' + json.dumps(kw))


# hdr1 (2026-11-22): correct-over-percent lands. `--expect-drops FILE` (path inside the branch, read from the branch's
# commit, see tools/expected_drops.py) turns the listed check-e drops into INFO; unlisted drops still fail the land.
# A queue runner started before mergequeue.py knew the flag does not pass it: then the RUNNING queue entry of this
# commit is asked for its `expect_drops`.
EXPECT = {'path': None}
ALLOW = {'exe_diff': False}


def expect_path(commit):
    if EXPECT['path']:
        return EXPECT['path']
    d = os.path.join(landq_dir(), 'e')
    try:
        for n in os.listdir(d):
            if n.endswith('.json'):
                try:
                    e = json.load(open(os.path.join(d, n)))
                except Exception:
                    continue
                if e.get('status') == 'RUNNING' and e.get('commit') == commit and e.get('expect_drops'):
                    return e['expect_drops']
    except OSError:
        pass
    return None


XD_DIR = 'tools/expected_drops/'


def branch_drop_files(wt, base, sha):
    """shp2 (2026-12-09): every tools/expected_drops/*.tsv the branch adds or changes relative to the integration base
    (merge-base..sha), i.e. its own list AND the lists of the branches it carries. g10r3 / sic6 / sic7 FAILED on drops
    they had listed because they were submitted without --expect-drops and only the flag's file was read."""
    if not base:
        return []
    mb = git(wt, 'merge-base', base, sha)
    if not mb:
        return []
    out = git(wt, 'diff', '--name-only', '--diff-filter=AM', mb, sha, '--', XD_DIR)
    return sorted(f for f in out.splitlines() if f.startswith(XD_DIR) and f.endswith('.tsv'))


def load_expected(wt, branch, base=None):
    """-> (path(s) or None, rows {addr: row}, error or None); rows come from the branch's own committed files: the
    --expect-drops file (if any) plus every expected-drops file the branch brings (branch_drop_files)"""
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import expected_drops
    sha = git(wt, 'rev-parse', branch + '^{commit}')
    path = expect_path(sha)
    paths = []
    if path:
        if os.path.isabs(path):
            # an absolute path in the submitter's worktree: keep the part below the worktree root (tools/...)
            path = path.replace(chr(92), '/')
            i = path.find('/tools/')
            path = path[i + 1:] if i >= 0 else os.path.basename(path)
        path = re.sub(r'^(\./)+', '', path.replace(chr(92), '/'))
        paths.append(path)
    auto = [f for f in branch_drop_files(wt, base, sha) if f not in paths]
    if not paths and not auto:
        return None, {}, None
    rows, errs = {}, []
    for f in paths + auto:
        p = sh(['git', 'show', '%s:%s' % (sha, f)], wt)
        if p.returncode:
            errs.append('expected-drops file %s is not committed on %s' % (f, branch))
            continue
        r, e = expected_drops.parse_text(p.stdout)
        if e:
            errs.append('expected-drops file %s: %s' % (f, '; '.join(e)[:300]))
        for a, row in r.items():
            rows.setdefault(a, row)       # the explicit file first, then the carried lists
    label = ', '.join(paths + ['%s (auto)' % f for f in auto])
    return label, rows, ('; '.join(errs) if errs else None)


def land_steps(wt, branch, name, nobuild, orig, before, target):
    """merge + checks + commit; target = the branch to fast-forward on success (None: merging in place, no gating)"""
    with PH('merge'):
        m = sh(['git', 'merge', '--no-edit', '-m', "Merge branch '%s'" % (name or branch), branch], wt)
    if m.returncode:
        files = git(wt, 'diff', '--name-only', '--diff-filter=U').splitlines()
        if files and all(f == GEN for f in files):
            # generated file: any side will do, the build below regenerates it from the merged sources
            sh(['git', 'checkout', '--ours', GEN], wt)
            sh(['git', 'add', GEN], wt)
            m = sh(['git', 'commit', '--no-edit', '-q'], wt)
            print('  %s conflicted: resolved by regeneration' % GEN, flush=True)
            files = []
    if m.returncode and files:
        left = resolve_pad_conflicts(wt, files)
        if not left or left == [GEN]:
            if left:
                sh(['git', 'checkout', '--ours', GEN], wt)
                sh(['git', 'add', GEN], wt)
            m = sh(['git', 'commit', '--no-edit', '-q'], wt)
            files = []
        else:
            files = left
    if m.returncode:
        files = [f for f in files if f != GEN] or files
        report = []
        for f in files:
            try:
                n = open(os.path.join(wt, f), errors='replace').read().count('<<<<<<<')
            except OSError:
                n = 0
            report.append('  %s (%d hunk%s)' % (f, n, '' if n == 1 else 's'))
        sh(['git', 'merge', '--abort'], wt)
        if git(wt, 'rev-parse', 'HEAD') != orig:
            sh(['git', 'reset', '--hard', orig], wt)
        print('land CONFLICT: %d file(s); tree restored to %s; needs the Opus integrator:' % (len(files), orig[:7]))
        print('LAND-RESULT: CONFLICT %s' % ', '.join(os.path.basename(f) for f in files)[:200])
        print('\n'.join(report) if report else m.stdout[-600:] + m.stderr[-600:])
        detail(kind='CONFLICT', files=files)
        return 2
    new = git(wt, 'rev-parse', 'HEAD')
    ff = len(git(wt, 'rev-list', '--parents', '-n', '1', 'HEAD').split()) == 2
    print('  merged cleanly (%s), checking ...' % ('fast-forward' if ff else 'merge commit'), flush=True)

    problems = []
    full = {'precheck': {}, 'regressions': []}
    fold_files = []
    exp_path, expected, exp_err = load_expected(wt, branch, orig)
    exp_lines = []
    if exp_err:
        problems.append(exp_err)
    elif exp_path:
        print('  expected drops: %d listed in %s' % (len(expected), exp_path), flush=True)
    problems += lost_annotations(wt, orig, 'HEAD', set(expected))
    light, exe_note, delta = False, '', ''
    if before is None:
        same, text = light_check(wt)
        print('  whole-exe check: ' + text, flush=True)
        if same:
            light, exe_note, delta = True, text, 'fast path'
        else:
            print('  running the full gates', flush=True)
            # the static baseline is of ORIG: visit it, then return to the candidate (-f: only build outputs are dirty)
            sh(['git', 'checkout', '-q', '-f', '--detach', orig], wt)
            before = static_baseline(wt)
            sh(['git', 'checkout', '-q', '-f', '--detach', new], wt)
    full_gates = not (nobuild or light)
    if full_gates:
        # ICF fold-annotation sync: which copy of a folded inline / compiler-generated function the linker keeps depends on
        # the objects and link order, so after ANY merge the FOLDED annotations (and the names of SYNTHETIC folded bodies)
        # may have to follow. Build, re-run tools/icffold.py --members --apply, and keep what it changes in the land commit.
        fold_files = fold_sync(wt)
        if fold_files:
            print('  icffold: annotation update in %s' % ', '.join(fold_files), flush=True)
    rts = None
    pad_note = ''
    rt_note = ''
    order_note, order_detail, equiv_note, g10_note = '', [], '', ''
    if full_gates:
        with PH('unit-count pads (resolve-pads)'):
            pad_files, pad_note = resolve_pads(wt, orig)
        if pad_files:
            fold_files = fold_files + pad_files
            FOLD_STATE['built_clean'] = False      # precheck rebuilds the re-solved units
        os.environ[PADS_ENV] = '1'
        # perfB: when the fold-sync build succeeded and icffold changed nothing, build/ already IS this tree: skip the
        # second (no-op) cmp.sh; precheck still runs every check on that build (LR2_LAND_REBUILD=1: old behaviour)
        reuse = FOLD_STATE['built_clean'] and not os.environ.get('LR2_LAND_REBUILD')
        if reuse:
            rts = rtsmoke_start(wt, orig)      # perfB2: parallel with a precheck that writes no sources
        with PH('precheck --base (%s, reccmp, checks)' % ('reusing the fold-sync build' if reuse else 'build')):
            equiv_arg = '--no-equiv' if os.environ.get('LR2_LAND_NOEQUIV') else '--equiv'
            out = precheck(wt, '--base', orig, equiv_arg, *(['--no-build'] if reuse else []))
        if not reuse:
            rts = rtsmoke_start(wt, orig)
        PH.precheck_stages(out)
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import stalecheck
        for why in stalecheck.check(os.path.join(wt, 'build')):
            problems.append('stale reccmp.json: rerun tools/cmp.sh (%s)' % why)
        after = parse(out)
        for k, (st, det) in after.items():
            if k in ('e', 'f') or st != 'FAIL':
                continue
            b = before.get(k, ('PASS', set()))
            newdet = det - b[1]
            if b[0] != 'FAIL' or newdet:
                full['precheck'][k] = sorted(newdet)
                problems.append('precheck %s FAIL: %s' % (k, '; '.join(sorted(newdet))[:400] or '(new)'))
        e = after.get('e')
        if e is None:
            problems.append('precheck produced no build check:\n' + out[-800:])
        elif e[0] == 'FAIL':
            import expected_drops
            exp_lines, unexp = expected_drops.split(sorted(e[1]), expected) if expected else ([], sorted(e[1]))
            if exp_lines:
                print('[INFO] expected drops (%s, correct-over-percent): %d\n%s' % (
                    exp_path, len(exp_lines), '\n'.join('       ' + x for x in exp_lines)), flush=True)
            if unexp or not e[1]:
                full['regressions'] = unexp
                problems.append('build/regression: ' + '; '.join(unexp)[:1500] if unexp else 'build/regression check failed:\n' + out[-800:])
        eq_problems, equiv_note = equiv_verdict(out)
        problems += eq_problems
        lines = out.splitlines()
        for i, line in enumerate(lines):
            if line.startswith('[PASS] e') or line.startswith('[FAIL] e'):
                delta = line[9:].strip()
            # advisory ordercheck result (tools/ordercheck.py): shown in the ledger line, never blocks the land
            m = re.match(r'\[(?:WARN|PASS)\] order\s+moved loads/stores across calls vs the original: (\d+) in (\d+)', line)
            if m:
                order_note = 'ordercheck %s WARN in %s fn' % (m.group(1), m.group(2))
                if m.group(1) != '0':
                    order_detail = [x.strip() for x in lines[i + 1:i + 41] if x.startswith('       ')]
        # informational: slight drops of untouched functions after a declaration moved earlier in their unit (tools/tieflip.py)
        tf = [x.strip() for x in out.splitlines() if x.startswith('       tie-flip candidate')]
        if tf:
            print('tie-flip candidates (notes/tieflips.tsv; tools/tieflip.py 0xADDR):')
            print(chr(10).join('  ' + x for x in tf[:30]))
        # gtr1: the G10 / S watch list (tools/g10watch.txt), the functions that flip with header counts: always shown
        try:
            import g10watch
            g10_note, g10_lines = g10watch.report(wt, orig, SHARED)
        except Exception as ex:  # noqa: BLE001 - advisory only, never blocks a land
            g10_note, g10_lines = 'G10 watch error: %s' % str(ex)[:60], []
        if g10_lines:
            print('%s (tools/g10watch.txt; base %s):' % (g10_note, orig[:7]))
            print(chr(10).join(g10_lines), flush=True)
        if os.path.exists(os.path.join(wt, 'tools', 'liblink.py')):
            with PH('whole-exe check (link --nodebug)'):
                same, text = exe_check(wt)
            print('  whole-exe check: ' + text, flush=True)
            if same is None or not (same or ALLOW['exe_diff']):
                problems.insert(0, 'whole-exe check: %s%s' % (
                    text, '' if same is None else ' (intended: resubmit with --allow-exe-diff)'))
            else:
                exe_note = text if same else text.split(' (')[0] + ' (allowed)'
    rt_word, rt_lines = rtsmoke_finish(rts)
    if rt_word:
        rt_note = 'rtsmoke ' + rt_word
        print('  runtime smoke %s:%s' % (rt_word, ''.join('\n    ' + l for l in rt_lines)), flush=True)
        if rt_word == 'FAIL':
            full['runtime'] = rt_lines
            problems.append('runtime smoke (hooked race, tools/rtgate.sh) FAIL: ' + ' / '.join(
                l.strip()[2:] for l in rt_lines if l.startswith('  - '))[:400])
    # sco13 (plan 12-13 S0): accepted drops are only trustworthy when verified -- equiv on every score drop from 100 and,
    # for physics / collision code, a real hooked-race PASS. Skipped when the land already fails (the tree is reset anyway).
    drop_note = ''
    if exp_lines and not problems and not nobuild and not os.environ.get('LR2_LAND_NOEQUIV'):
        import expected_drops
        with PH('expected drops: equiv'):
            eq_problems, eq_note = expected_drops.equiv_drops(wt, exp_lines)
        changed = git(wt, 'diff', '--name-only', orig, 'HEAD').splitlines()
        race_problems, race_note = expected_drops.race_verdict(wt, [c for c in changed if c != GEN], exp_lines, rt_word)
        problems += eq_problems + race_problems
        drop_note = '; '.join(x for x in (eq_note, race_note) if x)
        if drop_note:
            print('  ' + drop_note, flush=True)
    if problems:
        sh(['git', 'reset', '--hard', orig], wt)
        print('land FAILED, tree reset to %s (nothing kept):' % orig[:7])
        for p in problems:
            print('  - ' + p)
        print('LAND-RESULT: REGRESSION ' + ' | '.join(problems)[:300].replace(chr(10), ' '))
        detail(kind='REGRESSION', problems=problems, **full)
        return 1
    if exp_lines:
        # accepted drops -> the cumulative repair list, committed with the land
        import expected_drops
        landing = '%s@%s %s' % (name or branch, git(wt, 'rev-parse', '--short', branch + '^{commit}'), time.strftime('%Y-%m-%d'))
        expected_drops.append_ledger(wt, expected_drops.ledger_rows(exp_lines, expected, landing))
        fold_files = fold_files + [expected_drops.LEDGER.replace(chr(92), '/')]
        sh(['git', 'add', fold_files[-1]], wt)
        delta = 'expected drops %d (tools/repair_ledger.tsv); %s' % (len(exp_lines), delta)
    # regenerated stubs
    dirty = git(wt, 'status', '--porcelain', '--untracked-files=no').splitlines()
    if dirty:
        rest = [l for l in dirty if not l.endswith('src/stubs_auto.cpp') and l.split(None, 1)[-1].replace(chr(92), '/') not in fold_files]
        sh(['git', 'add', 'src/stubs_auto.cpp'] + fold_files, wt)
        if ff:
            sh(['git', 'commit', '-q', '-m', 'Regenerate stubs%s after merging %s' % (
                ' / unit-count pads' if pad_note else '', branch)], wt)
        else:
            sh(['git', 'commit', '-q', '--amend', '--no-edit'], wt)
        if rest:
            print('  note: other tracked files changed during the build and were left uncommitted:\n' + '\n'.join(rest))
    if target:
        # publish the verified candidate: fast-forward the branch only if nobody moved it during the land
        new = git(wt, 'rev-parse', 'HEAD')
        u = sh(['git', 'update-ref', '-m', 'land %s (verified candidate)' % (name or branch), 'refs/heads/' + target, new, orig], wt)
        if u.returncode:
            now_ = git(wt, 'rev-parse', '--short', 'refs/heads/' + target)
            print('land FAILED: %s moved during the land (%s, was %s); the verified candidate %s is discarded' % (
                target, now_, orig[:7], new[:7]))
            print('LAND-RESULT: MOVED %s moved during the land (now %s, was %s); resubmit' % (target, now_, orig[:7]))
            detail(kind='MOVED', target=target, now=now_, orig=orig)
            return 1
    # the built tree is the new HEAD (only generated stubs differ): share its reccmp JSON as HEAD's base cache
    cur = os.path.join(wt, 'build', 'precheck_cur.json')
    if full_gates and os.path.exists(cur):
        cache = os.path.join(SHARED, 'notes', 'reccmp_cache', git(wt, 'rev-parse', 'HEAD') + '.json')
        try:
            os.makedirs(os.path.dirname(cache), exist_ok=True)
            shutil.copyfile(cur, cache + '.tmp')
            os.replace(cache + '.tmp', cache)
        except OSError:
            pass
    if full_gates:
        with PH('fixledger'):
            record_fixes(wt, orig, git(wt, 'rev-parse', 'HEAD'), name or branch)
    extra = '; '.join(x for x in (exe_note, order_note, equiv_note, rt_note, drop_note, pad_note, g10_note) if x)
    if order_detail:
        print('ordercheck WARNs (advisory: a load/store crossed a call differently from the original; read the original order):')
        print(chr(10).join('  ' + x for x in order_detail))
    print('land OK: %s -> %s  %s' % (orig[:7], git(wt, 'rev-parse', '--short', 'HEAD'), delta))
    print('LAND-RESULT: OK %s%s' % (delta, ('  [' + extra + ']') if extra else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
