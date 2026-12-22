#!/usr/bin/env python
"""The coordinator's verify step as one command.

  tools/ship.sh <ref> [--push] [--no-build] [--keep-going] [--no-cache] [--force] [--full]

IDENTICAL EXE (son451): the clean build is relinked without /debug and compared with the original. Identical: sizecheck
and the runtime gate are skipped (the bytes are the original's), and the public claim is checked instead: at least as
many functions as README.md states, every function and vtable at 100%. Different, --no-build, --full or
LR2_SHIP_FULL=1: the gates of step 3 run.

1. updates ../lr2-wt/verify to <ref> (detached), clean build (rm -rf build; tools/cmp.sh)
2. reccmp -> notes/reccmp.json (shared notes); prints implemented/annotated and game functions at 100%
   and the delta against the previous successful ship (ledger notes/progress/ships.json)
3. FAILS loudly (exit 1) on: build failure, any 100% function that fails tools/sizecheck.py's independent
   full-extent test (a new one; known ones live in tools/sizecheck_known.txt), any function that was at 100% at the previous ship and is not
   now (addresses listed), tracked non-code files / blobs over 500 KB in <ref>, and a runtime regression
   (tools/rtgate.sh: all hooks in the original game vs tools/rtgate_baseline.json; --no-rtgate / LR2_RTGATE=0 skip)
4. on success: appends the ledger, runs progress_data.py and progress_history.py (dashboard JSON in
   notes/progress), and with --push does `git push origin <sha>:refs/heads/main` (never forced).
`tools/ship.sh --mark-pushed <ref>` flags an already-pushed ref in the ledger (history uses pushed entries).
The clean build goes through the object cache (tools/pbuild.py); --no-cache (and automatically every 10th ship)
compiles everything from scratch, uncached, as the periodic proof that cached objects are still right.
The ledger keeps each ship's reccmp JSON as notes/reccmp_cache/<sha>.json (shared with precheck).
Runs under the slot pool "verify" (max 1), so two ships never share the verify worktree: ship.py takes the pool
ITSELF (the queue runner calls ship.py directly, not ship.sh). The verify worktree is ../lr2-wt/verify (LR2_VERIFY
overrides), never the integrator worktree, so a ship cannot disturb or see a land in progress; with land gating
(tools/land.py) the integration branch only ever points at verified lands.
NO DOUBLE SHIPS (auto1): once the pool is held, a commit that ships.json already has as verified (and pushed, when
--push) is skipped with exit 0; verified but not pushed + --push -> push only; a commit that is an ancestor of the
last pushed ship is skipped (its push would not be a fast-forward). --force verifies anyway.
POST-SHIP HOOK: after a successful ship (and push when --push) tools/postship.py regenerates every dashboard dataset
(progress_data/history/plan/treemap), updates the "Verified state" line of notes/HANDOFF.md (when pushed) and writes
 for the coordinator's upload. A hook failure never fails the ship.
"""
import json
import re
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.environ.setdefault('LR2_CPU_CLASS', 'verify')   # CPU budget class of the clean build (tools/slots.py)
SHARED = os.environ.get('LR2_SHARED', ROOT)
NOTES = os.path.join(SHARED, 'notes')
LEDGER = os.path.join(NOTES, 'progress', 'ships.json')
VERIFY = os.environ.get('LR2_VERIFY') or os.path.join(os.path.dirname(SHARED), 'lr2-wt', 'verify')
DENY_EXT = {'exe', 'dll', 'iso', 'mip', 'md2', 'aif', 'aiff', 'bcd', 'gtc', 'mp3', 'wav', 'bmp', 'tga', 'avi', 'bik',
            'lib', 'obj', 'pdb', 'zip', '7z', 'ogg', 'png', 'jpg', 'dds', 'bin', 'dat'}
BIG = 500 * 1024
# Our own files that may exceed BIG or carry a denied extension (coordinator, 2026-11-28): the toolchain hash list
# (tools/fetch_toolchain.py) and libogg objects we compiled from the BSD sources (third_party/xiph/ogg/prebuilt/).
ALLOW = ('tools/toolchain.sha256', 'third_party/xiph/ogg/prebuilt/')


_LAP = [time.time()]


def lap(name):
    """phase timing (perfB): `[SHIP-TIME] <phase> <s>` since the previous lap"""
    now = time.time()
    print('  [SHIP-TIME] %-28s %6.1f s' % (name, now - _LAP[0]), flush=True)
    _LAP[0] = now


def split_accepted(lost, ledger_text, prev_time):
    """lost: '0xADDR name: 100% -> x' lines; -> (unlisted lines, [(line, ledger reason)]). A drop is accepted when
    tools/repair_ledger.tsv has a row for its address whose landing date (column 5 'w/tag@sha YYYY-MM-DD') is >= the
    previous ship's date (rows carry a date only, so same-day rows count)."""
    since = (prev_time or '')[:10]
    rows = {}
    for ln in ledger_text.splitlines():
        c = ln.split('\t')
        if ln.startswith('#') or len(c) < 6:
            continue
        m = re.search(r'(\d{4}-\d\d-\d\d)\s*$', c[4])
        if m and m.group(1) >= since:
            try:
                rows.setdefault(int(c[0], 16), '%s: %s' % (c[4].strip(), c[5].strip()))
            except ValueError:
                pass
    bad, ok = [], []
    for l in lost:
        m = re.match(r'(0x[0-9a-fA-F]+)', l)
        a = int(m.group(1), 16) if m else None
        (ok if a in rows else bad).append((l, rows[a]) if a in rows else l)
    return bad, ok


def run(cmd, cwd=None, check=True, **kw):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors='replace', **kw)
    if check and p.returncode:
        sys.exit('ship: %s failed (%d): %s' % (' '.join(cmd), p.returncode, (p.stdout + p.stderr)[-600:]))
    return p


import lr2common  # the shared helpers (sco36)


def git(*a, cwd=None, check=True):
    return lr2common.git(*a, cwd=cwd or SHARED, check=check)
def load_ledger():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import progress_history
    progress_history.ensure_ledger()
    try:
        return json.load(open(LEDGER))
    except Exception:
        return []


def save_ledger(l):
    os.makedirs(os.path.dirname(LEDGER), exist_ok=True)
    json.dump(l, open(LEDGER, 'w'), indent=1)


def funcs(path):
    d = json.load(open(path))
    import reccmp_noise
    import expected_drops
    waived = expected_drops.waived(ROOT)   # tools/gate_waivers.tsv
    e = [x for x in reccmp_noise.normalize(d['data'])
         if x.get('type') == 1 and not x.get('stub') and not x.get('library') and int(x['address'], 16) not in waived]
    return d, {int(x['address'], 16): (x.get('name'), x.get('matching', 0.0)) for x in e}


def claim_fails(doc, readme_text, waived):
    """the README's "N functions, library code included, all at 100%" against this reccmp JSON -> [failures]"""
    low = ['0x%x %s' % (int(x['address'], 16), x.get('name')) for x in doc['data']
           if x.get('type') in (1, 5) and (x.get('stub') or x.get('matching', 0.0) < 1.0) and int(x['address'], 16) not in waived]
    out = []
    if low:
        out.append('%d function(s) / vtable(s) below 100%% although the exe is identical (annotation / pairing broken): %s'
                   % (len(low), '; '.join(low[:20])))
    m = re.search(r'([\d,]+) functions, library code included, all at 100%', readme_text)
    n = sum(1 for x in doc['data'] if x.get('type') == 1)
    if not m:
        out.append('README.md no longer states the function count in the form claim_fails() reads')
    elif n < int(m.group(1).replace(',', '')):
        out.append('reccmp pairs %d functions, README.md says %s' % (n, m.group(1)))
    return out


def check_tracked(sha):
    bad = []
    for line in git('ls-tree', '-r', '-l', sha).splitlines():
        meta, name = line.split('\t', 1)
        size = meta.split()[-1]
        size = int(size) if size.isdigit() else 0
        ext = name.rsplit('.', 1)[-1].lower() if '.' in os.path.basename(name) else ''
        if name == ALLOW[0] or name.startswith(ALLOW[1]):
            continue
        if ext in DENY_EXT or size > BIG:
            bad.append('%s (%d bytes)' % (name, size))
    return bad


def post_hook(sha, pushed):
    """tools/postship.py: dashboard datasets + HANDOFF verified line + DASHBOARD_STALE. Never fails the ship."""
    try:
        r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'postship.py'), sha] + (['--pushed'] if pushed else []),
                           capture_output=True, text=True, errors='replace', timeout=1800, env=dict(os.environ, LR2_SHARED=SHARED))
        out = (r.stdout + r.stderr).strip().splitlines()
        for l in out[-6:]:
            print('  ' + l)
        if r.returncode:
            print('  post-ship hook exit %d (ship still OK)' % r.returncode)
    except Exception as ex:
        print('  post-ship hook failed: %r (ship still OK)' % (ex,))


def do_push(sha, ledger, entry, env):
    r = run(['git', 'push', 'origin', '%s:refs/heads/main' % sha], cwd=SHARED, check=False)
    print((r.stdout + r.stderr).strip())
    if r.returncode:
        print('ship FAIL: push refused (not a fast-forward of origin/main?)')
        return False
    entry['pushed'] = True
    # origin/integration followed only by hand and went stale (a worker reset to it): push the same sha there too,
    # never forced; a refusal (integration ahead / diverged) is reported but does not fail the ship
    r2 = run(['git', 'push', 'origin', '%s:refs/heads/integration' % sha], cwd=SHARED, check=False)
    print((r2.stdout + r2.stderr).strip())
    if r2.returncode:
        print('ship WARN: origin/integration not updated (not a fast-forward?); main was pushed')
    save_ledger(ledger)
    run([sys.executable, os.path.join(ROOT, 'tools', 'progress_history.py')], env=env, check=False)
    return True


def is_ancestor(a, b):
    return run(['git', 'merge-base', '--is-ancestor', a, b], cwd=SHARED, check=False).returncode == 0


def already_done(sha, ledger, push):
    """-> (exit code, message) when this ship has nothing to do, 'push' when only the push is missing, else None"""
    done = [e for e in ledger if e['commit'] == sha[:7] and e.get('ok')]
    if done and (done[-1].get('pushed') or not push):
        return 0, 'ship: %s already verified%s (%s); nothing to do (--force re-verifies)' % (
            sha[:7], ' and pushed' if done[-1].get('pushed') else '', done[-1].get('time'))
    last = next((e for e in reversed(ledger) if e.get('ok') and e.get('pushed')), None)
    if last and last['commit'] != sha[:7]:
        p = run(['git', 'rev-parse', '-q', '--verify', last['commit'] + '^{commit}'], cwd=SHARED, check=False).stdout.strip()
        if p and is_ancestor(sha, p):
            return 0, 'ship: %s is already contained in the last pushed ship %s; nothing to do' % (sha[:7], last['commit'])
    if done and push:
        return 'push'
    return None


def main():
    a = sys.argv[1:]
    if not os.environ.get('LR2_SHIP_LOCKED') and not os.environ.get('LR2_NOSLOT'):
        # one ship at a time in the verify worktree, whoever calls (ship.sh, the queue runner, tools/shipwatch.py)
        env = dict(os.environ, LR2_SHIP_LOCKED='1')
        env.setdefault('LR2_CPU_CLASS', 'verify')
        return subprocess.call([sys.executable, os.path.join(ROOT, 'tools', 'slots.py'), 'run', 'verify', '1', '--',
                                sys.executable, os.path.abspath(__file__)] + a, env=env)
    push = '--push' in a
    nobuild = '--no-build' in a
    nocache = '--no-cache' in a
    mark = '--mark-pushed' in a
    refs = [x for x in a if not x.startswith('--')]
    if len(refs) != 1:
        print(__doc__)
        return 2
    sha = git('rev-parse', refs[0] + '^{commit}')
    ledger = load_ledger()
    if mark:
        for e in ledger:
            if e['commit'] == sha[:7] or e['commit'] == sha:
                e['pushed'] = True
        save_ledger(ledger)
        print('marked pushed:', sha[:7])
        return 0
    env = dict(os.environ, LR2_SHARED=SHARED)
    if '--force' not in a:
        d = already_done(sha, ledger, push)
        if d == 'push':
            entry = [e for e in ledger if e['commit'] == sha[:7] and e.get('ok')][-1]
            print('ship: %s already verified (%s); pushing only' % (sha[:7], entry.get('time')), flush=True)
            if not do_push(sha, ledger, entry, env):
                return 1
            post_hook(sha, True)
            print('ship OK %s (verified earlier; pushed to origin main)' % sha[:7])
            return 0
        if d:
            print(d[1])
            return d[0]
    t0 = time.time()
    _LAP[0] = t0
    print('ship %s (%s)' % (refs[0], sha[:10]), flush=True)
    if not os.path.isdir(VERIFY):
        git('worktree', 'add', '--detach', VERIFY, sha)
    if git('status', '--porcelain', '--untracked-files=no', cwd=VERIFY):
        print('ship: verify worktree has tracked modifications; refusing (git -C %s status)' % VERIFY)
        return 1
    git('checkout', '-q', '--detach', sha, cwd=VERIFY)
    bdir = os.path.join(VERIFY, 'build')
    if not nobuild:
        every = 10
        if not nocache and (len(ledger) + 1) % every == 0:
            nocache = True
            print('ship: every %dth ship builds from scratch: object cache OFF for this verify build' % every, flush=True)
        elif nocache:
            print('ship: --no-cache: object cache OFF for this verify build', flush=True)
        print('clean build in %s ...%s' % (VERIFY, ' (from scratch, uncached)' if nocache else ' (object cache on)'), flush=True)
        subprocess.run(['rm', '-rf', bdir])
        with open(os.path.join(VERIFY, 'ship_cmp.txt'), 'w') as f:
            r = subprocess.run(['bash', 'tools/cmp.sh'], cwd=VERIFY, stdout=f, stderr=subprocess.STDOUT,
                               env=dict(os.environ, **({'LR2_NOCACHE': '1'} if nocache else {})))
        if r.returncode:
            print('ship FAIL: build failed; see %s (tail below)' % os.path.join(VERIFY, 'ship_cmp.txt'))
            print(''.join(open(os.path.join(VERIFY, 'ship_cmp.txt'), errors='replace').readlines()[-15:]))
            return 1
        print('  build %d s' % (time.time() - t0), flush=True)
        lap('checkout + clean build')
    identical = False
    if not nobuild:
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import land
        same, text = land.exe_check(VERIFY)
        print('  whole-exe check: ' + text, flush=True)
        identical = bool(same) and '--full' not in a and not os.environ.get('LR2_SHIP_FULL')
        lap('whole-exe check')
    cache = os.path.join(NOTES, 'reccmp_cache', sha + '.json')
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    tmp = cache + '.tmp'
    if os.path.exists(tmp):
        os.remove(tmp)
    tr = time.time()
    fr = os.path.join(ROOT, 'tools', 'reccmp_fresh.py')
    if not nobuild and os.path.exists(fr) and run([sys.executable, fr, bdir, VERIFY, '--copy-to', tmp], check=False).returncode == 0:
        print('  reccmp: reused the JSON of the clean build (tools/reccmp_fresh.py)', flush=True)   # perfB: no 2nd run
    else:
        run(['reccmp-reccmp', '--target', 'LEGORACERS2', '--json', tmp, '--silent'], cwd=bdir, check=False)
        print('  reccmp %d s' % (time.time() - tr), flush=True)
    if not os.path.exists(tmp):
        print('ship FAIL: reccmp produced no JSON')
        return 1
    os.replace(tmp, cache)
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import stalecheck
    stale = stalecheck.check(bdir, rj=cache)
    if stale:   # the verdict below would describe another link than the exe it is attributed to
        print('ship FAIL: stale reccmp.json: rerun tools/cmp.sh')
        for why in stale:
            print('  - ' + why)
        os.remove(cache)
        return 1
    with open(cache, 'rb') as s, open(os.path.join(NOTES, 'reccmp.json'), 'wb') as d:
        d.write(s.read())
    tf = os.path.join(bdir, 'staticpairs_thunks.txt')   # paired byte-identical thunks count as exact (progress_common)
    with open(os.path.join(NOTES, 'reccmp_thunks.txt'), 'wb') as d:
        if os.path.exists(tf):
            d.write(open(tf, 'rb').read())
    try:    # cache counts.py's output for `handback.py status`; never fails the ship
        cp = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'counts.py'), os.path.join(NOTES, 'reccmp.json')],
                            capture_output=True, text=True, timeout=120)
        if cp.returncode == 0 and 'HEADLINE' in cp.stdout:
            open(os.path.join(NOTES, 'headline_cache.txt'), 'w').write(cp.stdout)
    except Exception:
        pass
    lap('reccmp')
    doc, cur = funcs(cache)
    implemented = sum(1 for x in doc['data'] if x.get('type') == 1 and not x.get('stub'))
    annotated = doc.get('function_count', 0)

    fails = []
    # regressions vs previous successful ship
    prev = next((e for e in reversed(ledger) if e.get('ok') and e['commit'] != sha[:7] and e.get('exact') is not None), None)
    lost = []
    if prev:
        pj = os.path.join(NOTES, 'reccmp_cache', git('rev-parse', prev['commit'] + '^{commit}') + '.json')
        if os.path.exists(pj):
            _, old = funcs(pj)
            for ad in sorted(ad for ad, (_, m) in old.items() if m >= 1.0):
                now = cur.get(ad)
                if now is None or now[1] < 1.0:
                    lost.append('0x%x %s: 100%% -> %s' % (ad, old[ad][0], 'missing' if now is None else '%.2f%%' % (now[1] * 100)))
        else:
            print('  (no saved reccmp JSON for previous ship %s: regression check skipped)' % prev['commit'])
    if lost:   # tools/g10watch.txt (son212): header-count rows move without a listing
        import expected_drops
        watch, lost = expected_drops.watch_split(ROOT, lost)
        for l in watch:
            print('  INFO watch row (g10watch.txt): %s' % l)
    if lost:   # drops the land gate already accepted (tools/repair_ledger.tsv, recorded since the previous ship) are INFO
        led = git('show', sha + ':tools/repair_ledger.tsv', check=False) if prev else ''
        lost, accepted = split_accepted(lost, led, prev.get('time', ''))
        for l, why in accepted:
            print('  INFO accepted drop (repair_ledger): %s  [%s]' % (l, why))
    if lost:
        fails.append('%d function(s) lost 100%% since ship %s' % (len(lost), prev['commit']))
    if identical:
        import expected_drops
        readme = open(os.path.join(VERIFY, 'README.md'), encoding='utf-8', errors='replace').read()
        fails += claim_fails(doc, readme, expected_drops.waived(ROOT))
    # independent full-extent test of every 100% function (reccmp compares the original only over OUR length)
    sc = None if identical else run([sys.executable, os.path.join(ROOT, 'tools', 'sizecheck.py'), '--build', bdir, '--json', cache],
             env=dict(os.environ, LR2_SHARED=SHARED), check=False)
    sc_lines = [l for l in sc.stdout.splitlines() if l.strip()] if sc else []
    print('  ' + (sc_lines[0] if sc_lines else 'sizecheck: ' + ('skipped (exe identical)' if identical else 'no output')))
    for l in sc_lines[1:8]:
        print('  ' + l)
    if sc and sc.returncode:
        fails.append('sizecheck: function(s) at 100%% fail the independent full-extent test (tools/sizecheck.py): %s' %
                     '; '.join(l.strip() for l in sc_lines if ' FAIL ' in l or l.strip().startswith('FAIL'))[:600])
    lap('regression + sizecheck')
    bad = check_tracked(sha)
    if bad:
        fails.append('tracked non-code / oversized files: %s' % ', '.join(bad[:8]))

    # (vis1) runtime gate: the original game with all our hooks (scenario menu/race clean exits, visual menu within
    # tools/rtgate_baseline.json). ~2.5-3.5 min; on by default, LR2_RTGATE=0 or --no-rtgate skips it. Exit 2 (no
    # verdict after its bounded retries: harness/black-start trouble) is reported but does not fail the ship.
    if os.path.exists(os.path.join(VERIFY, 'tools', 'rtgate.py')) and '--no-rtgate' not in a \
            and os.environ.get('LR2_RTGATE', '1') != '0' and not nobuild and not identical:
        tg = time.time()
        with open(os.path.join(VERIFY, 'ship_rtgate.txt'), 'w') as f:
            # --ship (perfA): + the real-clock race (the path a player uses) and a fresh check of the cached reference
            r = subprocess.run(['bash', 'tools/rtgate.sh', '--ship'], cwd=VERIFY, stdout=f, stderr=subprocess.STDOUT,
                               env=dict(os.environ, LR2_SHARED=SHARED, LR2_CPU_CLASS='game'))
        tail = ''.join(open(os.path.join(VERIFY, 'ship_rtgate.txt'), errors='replace').readlines()[-8:])
        print('  rtgate %s in %d s (%s)' % ({0: 'PASS', 1: 'FAIL', 2: 'NO VERDICT'}.get(r.returncode, r.returncode),
                                            time.time() - tg, os.path.join(VERIFY, 'ship_rtgate.txt')), flush=True)
        if r.returncode == 1:
            fails.append('runtime gate (tools/rtgate.sh) FAILED:\n' + tail)
        elif r.returncode:
            print(tail)

    lap('tracked files + rtgate')
    # dashboard datasets (progress_data writes notes/progress/*.json)
    run([sys.executable, os.path.join(ROOT, 'tools', 'progress_data.py')], env=env, check=False)
    exact = None
    try:
        exact = json.load(open(os.path.join(NOTES, 'progress', 'summary.json')))[0]['functions_matched']
    except Exception as e:
        fails.append('progress_data.py gave no summary (%s)' % e)

    print('  implemented/annotated: %d/%d' % (implemented, annotated))
    print('  game functions at 100%%: %s' % exact)
    if prev:
        d = lambda k, v: (v - prev[k]) if prev.get(k) is not None and v is not None else None
        print('  delta vs %s: implemented %+d, annotated %+d, at 100%% %+d' % (
            prev['commit'], d('implemented', implemented) or 0, d('annotated', annotated) or 0, d('exact', exact) or 0))
    ok = not fails
    entry = {'time': time.strftime('%Y-%m-%dT%H:%M:%S%z'), 'commit': sha[:7], 'implemented': implemented, 'annotated': annotated,
             'exact': exact, 'ok': ok, 'pushed': False, 'regressions': len(lost)}
    ledger = [e for e in ledger if e['commit'] != sha[:7]] + [entry]
    save_ledger(ledger)
    if not ok:
        print('ship FAIL:')
        for f in fails:
            print('  - ' + f)
        for l in lost[:60]:
            print('    ' + l)
        return 1
    run([sys.executable, os.path.join(ROOT, 'tools', 'progress_history.py')], env=env, check=False)
    lap('progress data + history')
    if push and not do_push(sha, ledger, entry, env):
        return 1
    lap('push')
    post_hook(sha, push)
    lap('post-ship hook')
    print('ship OK %s in %d s%s' % (sha[:7], time.time() - t0, ' (pushed to origin main)' if push else ' (not pushed; use --push)'))
    return 0


if __name__ == '__main__':
    sys.exit(main())
