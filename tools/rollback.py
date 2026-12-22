#!/usr/bin/env python3
"""The rollback experiment (ROLLBACK.md): build with -DLR2_ROLLBACK=ON into build-port-rollback/, run a scenario of
tools/rt.py with port/rollback_test.cpp on, and say which memory differed after running the same ticks again.

  python tools/rollback.py [SCENARIO] [--n 30] [--every 300] [--cont a|c] [--set all|heap] [--skip TEXT]... [check args]
  python tools/rollback.py SCENARIO --netsim [--n 30] [--every 30]     what netplay needs, see below

The usual check against the original runs at the same time: with --cont a it shows that the test left no trace, with
--cont c that the game goes on from re-simulated state as the original does (in what the state trace, and with --draws /
--sound the logs, cover). Other arguments are those of `port.py check` (--draws --sound --frames N).

--netsim: our exe with "/netsim" (a simulation that does not look at what was drawn) against itself. First a run with the
test off, then one that goes on from re-simulated state (--cont c, --every = --n: every tick of the race is run again). The
state traces of the two must be equal bit for bit, every field of every frame; the first that differ are named."""
import argparse
import bisect
import collections
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

os.environ["LR2_ROLLBACK_BUILD"] = "1"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import port  # noqa: E402

BASE = 0x400000

# What still differs under --netsim (ROLLBACK.md): members written from what was drawn that only drawing and the object's
# own sun flare read. --drawn leaves them out, to see what else differs; without it they are compared and the run fails.
DRAWN = ["cWeaponBloodhound.m_ExhaustQuads", "cWeaponSlizer.m_Polys", "cWeaponNemesis.m_WhorlQuads",
         "cWeaponNemesis.m_WhispQuads", "cBonusVortex.m_Funnel", "cBonusVortex.m_Cone", "cSunFlare.m_Fade"]


def write_ranges():
    """.data / .bss of the units under src/ (not the platform layer, gfx, SDL or the C runtime), from lld's map."""
    root = (port.ROOT / "src").as_posix().split(":", 1)[1].lower()  # the object's path holds the source's
    out = []
    for line in (port.BUILD / "LEGORacers2.lldmap").read_text(errors="replace").splitlines():
        m = re.match(r"([0-9a-f]{8}) ([0-9a-f]{8}) +\d+         (\S.*):\((\.data|\.bss)([^)]*)\)$", line)
        if not m or root not in m[3].lower():
            continue
        if int(m[2], 16):
            out.append(f"{BASE + int(m[1], 16):x} {int(m[2], 16):x} {m[3][m[3].lower().find(root) + len(root) + 1:-4]}")
    if not out:
        port.die("no ranges found in the lld map")
    (port.BUILD / "rollback_ranges.txt").write_text("\n".join(out) + "\n")


class Names:
    def __init__(self):
        syms = []
        for line in port.MAP.read_text(errors="replace").splitlines():
            m = re.match(r" [0-9a-f]{4}:[0-9a-f]{8} +(\S+) +([0-9a-f]{16}) +(\S+)", line)
            if m:
                syms.append((int(m[2], 16), m[1], m[3]))
        syms.sort()
        self.addr = [s[0] for s in syms]
        self.syms = syms
        self.cache = {}

    def at(self, a):
        i = bisect.bisect_right(self.addr, a) - 1
        if i < 0 or a - self.addr[i] > 0x10000:
            return None
        return self.syms[i][1], a - self.addr[i], self.syms[i][2]

    def demangle(self, names):
        names = sorted(set(names) - set(self.cache))
        if names:
            tool = port.BIN / "llvm-cxxfilt.exe"
            p = subprocess.run([str(tool), "--strip-underscore"], input="\n".join(names), capture_output=True, text=True)
            self.cache.update(zip(names, p.stdout.splitlines()))


def summarise(path, names):
    diffs = collections.defaultdict(lambda: {"blocks": set(), "windows": set(), "bytes": 0, "offs": collections.Counter(), "ex": []})
    ticks, resim, sizes, saves, restores, config, other = [], [], [], [], [], "", []
    windows, clean = set(), collections.Counter()
    callers = set()
    changed = collections.defaultdict(list)
    rows = []
    for line in path.read_text(errors="replace").splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "TICK":
            ticks.append(float(p[1]))
        elif p[0] == "CHANGED":
            changed[p[1]].append((int(p[3]), int(p[5]), int(p[7])))
        elif p[0] == "RESIM":
            if p[2] != "c2":
                restores.append(float(p[4]))
            resim += [float(x) for x in p[6:]]
        elif p[0] == "START":
            saves.append(float(p[-1]))
        elif p[0] == "SIZE":
            sizes.append((float(p[3]), int(p[5]), int(p[7]), float(p[9])))
        elif p[0] == "SUMMARY":
            windows.add(p[1])
            clean[p[2]] += p[3] == "0"
        elif p[0] == "DIFF" and p[3] in ("h", "H", "d") and len(p) >= 9:
            rows.append(p)
        elif p[0] == "RAND":
            s = names.at(int(p[1], 16))
            callers.add(s[0] if s else p[1])
        elif p[0] == "CONFIG":
            config = line
        else:
            other.append(line)
    symbols = []
    for p in rows:
        region, at, size, tag, head = p[3], int(p[4], 16), int(p[5]), int(p[6], 16), int(p[7], 16)
        if region == "d":
            for item in p[9:]:
                s = names.at(at + int(item.split(":")[0], 16))
                symbols.append(s[0] if s else "?")
        else:
            h, t = names.at(head), names.at(tag)
            symbols += [x[0] for x in (h, t) if x]
    names.demangle(symbols)

    def dm(s):
        return names.cache.get(s, s)

    for p in rows:
        window, pair, region = p[1], p[2], p[3]
        at, size, tag, head, nbytes = int(p[4], 16), int(p[5]), int(p[6], 16), int(p[7], 16), int(p[8])
        items = [(int(o, 16), x, y) for o, x, y in (i.split(":") for i in p[9:])]
        if region == "d":
            keys = []
            for off, x, y in items:
                s = names.at(at + off)
                keys.append(((pair, "static", f"{dm(s[0])} [{s[2].replace('.cpp.obj', '')}]" if s else f"{at + off:x}"), s[1] if s else 0, x, y))
        else:
            h, t = names.at(head), names.at(tag)
            vtable = h and h[0].startswith("__ZTV") and h[1] == 8
            kind = dm(h[0]).replace("vtable for ", "") if vtable else f"{size} bytes from {dm(t[0]) if t else hex(tag)}"
            if vtable and t:
                kind += f" (new in {dm(t[0]).split('(')[0]})"
            keys = [((pair, "heap" if region == "h" else "header", kind), off, x, y) for off, x, y in items]
        for key, off, x, y in keys:
            d = diffs[key]
            d["blocks"].add(at)
            d["windows"].add(window)
            d["offs"][off] += 1
            if len(d["ex"]) < 3:
                d["ex"].append(f"+{off:x} {x}/{y}")
        if keys:
            diffs[keys[0][0]]["bytes"] += nbytes

    def med(v):
        return sorted(v)[len(v) // 2] if v else 0

    def top(v):
        return sorted(v)[int(len(v) * 0.99)] if v else 0

    print(config)
    names.demangle(callers)
    print("rand() called from: " + ", ".join(sorted(names.cache.get(c, c) for c in callers)))
    for o in other[:10]:
        print(o)
    print(f"windows compared {len(windows)}; with no difference: ab {clean['ab']}, bc {clean['bc']}")
    print(f"tick us: in play median {med(ticks):.0f} p99 {top(ticks):.0f} (n {len(ticks)}); re-run median {med(resim):.0f} p99 {top(resim):.0f}")
    print(f"snapshot us: first save {med(saves):.0f}, save {med([s[0] for s in sizes]):.0f}, restore {med(restores):.0f}; "
          f"allocated heap {med([s[1] for s in sizes])} bytes in {med([s[2] for s in sizes])} blocks, copy {med([s[3] for s in sizes]):.0f} us")
    for k, title in (("1", "1 tick"), ("n", "a window's ticks")):
        if changed[k]:
            pages, nbytes, data = (med([c[i] for c in changed[k]]) for i in range(3))
            print(f"changed by {title} (re-run, median): heap {pages} pages of 4 KB, {nbytes} bytes; .data/.bss {data} bytes")
    for pair, title in (("ab", "normal play (with rendering and sound) against the first re-run"), ("bc", "first re-run against the second")):
        keys = sorted((k for k in diffs if k[0] == pair), key=lambda k: (-len(diffs[k]["windows"]), k[1], k[2]))
        print(f"\n== {pair}: {title}: {len(keys)} kinds of differing memory")
        for k in keys:
            d = diffs[k]
            offs = " ".join(f"{o:x}" for o, _ in d["offs"].most_common(8))
            print(f"  {k[1]:6} w{len(d['windows'])} n{len(d['blocks'])} b{d['bytes']}  {k[2]}  offs {offs}  e.g. {', '.join(d['ex'][:2])}")


def trace_names(scenario):
    """The names of a trace line's values, after the frame number and the second column."""
    import rt
    import rtstate
    rt.scenario_env(scenario)  # some scenarios trace more fields (LR2_TRACE_EXTRA), as port.Run does
    return [n for n, _ in rtstate.columns(rtstate.race_fields() + rtstate.object_fields())], rtstate


def compare_traces(scenario, ref, got):
    """Our trace with the test off against ours with it on. -> True if equal in every value of every line"""
    names, rs = trace_names(scenario)
    x, y = ([l.split() for l in p.read_text().splitlines()] for p in (ref, got))
    if x and len(x[0]) - 2 != len(names):
        print(f"netsim: the trace has {len(x[0]) - 2} values, {len(names)} names: cannot name them")
        return False
    seen, ignored = {}, {}
    n = 0
    for p, q in zip(x, y):
        if p[0] != q[0] or len(p) != len(q):
            seen.setdefault("(line)", (p[0], len(p), len(q)))
            break
        same = True
        for i, (u, v) in enumerate(zip(p[2:], q[2:])):
            if u != v:
                (ignored if rs._ignore(names[i]) else seen).setdefault(names[i], (p[0], u, v))
                same &= rs._ignore(names[i])
        n += same
    if len(x) != len(y):
        seen.setdefault("(number of lines)", (min(len(x), len(y)), len(x), len(y)))
    print(f"netsim: test off against re-run: {len(x)} / {len(y)} lines, {n} equal, {len(seen)} fields ever differ")
    for name, (f, u, v) in sorted(seen.items(), key=lambda kv: int(kv[1][0]))[:30]:
        print(f"  first frame {f}: {name}: off {u}, re-run {v}")
    if ignored:
        print("  not compared (as in `check`), but different: " + ", ".join(f"{k} from frame {v[0]}" for k, v in ignored.items()))
    return not seen and len(x) > 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("scenario", nargs="?", default="race")
    p.add_argument("--n", type=int, default=30)
    p.add_argument("--every", type=int, default=300)
    p.add_argument("--cont", default="a", choices=["a", "c"])
    p.add_argument("--set", default="all", choices=["all", "heap"])
    p.add_argument("--skip", action="append", default=[])
    p.add_argument("--dry", action="store_true", help="snapshot and restore only")
    p.add_argument("--netsim", action="store_true", help="/netsim, re-run against our own run with the test off")
    p.add_argument("--frame", type=int, help="with --netsim: name the members that differ in this frame")
    p.add_argument("--max", type=int, default=40)
    p.add_argument("--without", action="append", default=[], metavar="Class.member",
                   help="with --netsim, for looking behind a known difference: leave this member out of both traces")
    p.add_argument("--drawn", action="store_true", help="with --netsim: --without every member in DRAWN")
    a, rest = p.parse_known_args()
    if a.drawn:
        a.without += DRAWN
    if a.netsim:
        a.cont = "c"
        a.every = a.n if "--every" not in sys.argv else a.every
        os.environ["LR2_OUR_ARGS"] = "/netsim"
        if a.without:
            os.environ["LR2_WITHOUT"] = ",".join(a.without)
            print("NOT the whole comparison, left out: " + ", ".join(a.without))
        rest.append("--full")
    if port.build():
        return 1
    write_ranges()
    out = port.BUILD / "out" / f"{a.scenario}-n{a.n}-{a.set}-{a.cont}{'-dry' if a.dry else ''}{''.join('-no' + re.sub(r'[^A-Za-z]', '', s) for s in a.skip)}"
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    os.environ["LR2_ROLLBACK"] = ",".join([f"n={a.n}", f"every={a.every}", f"cont={a.cont}", f"set={a.set}", f"dry={int(a.dry)}",
                                           *(f"skip={s}" for s in a.skip), f"dir={out}"])
    check = [sys.executable, str(port.ROOT / "tools/port.py"), "check", a.scenario, *rest]
    trace = port.BUILD / "runs" / f"{a.scenario}-ours" / "trace.txt"
    if a.netsim:
        env = {k: v for k, v in os.environ.items() if k != "LR2_ROLLBACK"}
        if a.frame:
            env["LR2HOOK_OBJDUMP"], env["LR2HOOK_OBJDUMPOUT"] = str(a.frame), str(out / "objects-off.txt")
            os.environ["LR2HOOK_OBJDUMP"], os.environ["LR2HOOK_OBJDUMPOUT"] = str(a.frame), str(out / "objects-rerun.txt")
        ref = subprocess.run(check, env=env, capture_output=True, text=True)
        print("test off, against the original (what /netsim changes):\n" + ref.stdout.rstrip())
        if ref.returncode == 2 or not trace.exists():
            return 2
        shutil.copy2(trace, out / "trace-off.txt")
    rc = subprocess.run(check, capture_output=a.netsim).returncode
    log = out / "rollback.log"
    if not log.exists():
        print("no rollback.log")
        return 2
    summarise(log, Names())
    print(f"log: {log}")
    if a.netsim:
        if not trace.exists():
            return 2
        shutil.copy2(trace, out / "trace-rerun.txt")
        same = compare_traces(a.scenario, out / "trace-off.txt", out / "trace-rerun.txt")
        if a.frame:
            dumps = [out / "objects-off.txt", out / "objects-rerun.txt"]
            if not all(d.exists() for d in dumps):
                print(f"no object dump of frame {a.frame}")
                return 2
            port.object_diff(a.frame, *(port.object_words(d) for d in dumps), a.max, ("off", "re-run"))
        return 0 if same else 1
    return rc


if __name__ == "__main__":
    sys.exit(main())
