#!/usr/bin/env python3
"""Portable build: build it, run it, and compare its behaviour with the original exe, frame by frame. See PORTING.md.

  python tools/port.py build [ninja args]      configure if needed, incremental build in build-port/
  python tools/port.py gate                    THE CHECK: build, then `check race`. Exit 0 pass, 1 fail, 2 could not run
  python tools/port.py check [SCENARIO ...]    scripted, fixed-clock, headless runs (tools/rt.py SCENARIOS: race, menu,
                                               builder, pause, weapons ...) in parallel; the game state of every frame is
                                               compared with the original's and a run ends at its first different frame
      --frames N        stop after N presented frames       --every N   compare every Nth frame (default 1)
      --full            do not stop at the first difference: list the first difference of each field
      --fresh           run the original again instead of using its cached trace
      --real-display    use the real Direct3D (window on the desktop) instead of the null device
  python tools/port.py addr 0xADDR ...         function and source line of addresses of our exe
  python tools/port.py setup --shared DIR [--game EXE]   once per machine: where the DirectX 8 SDK (DIR/tools/dx8sdk), the
                                               Direct3D capture (DIR/build-hook/d3d8_capture.txt) and the original exe are

The harness is lr2tap.dll + lr2launch.exe (hook/, built with the game): no original code is changed on disk and no game
data is copied. The original's traces are cached in build-ref/ of the main checkout (git-ignored)."""
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc

TOOLS = tc.DEST
BUILD = ROOT / "build-port"
REF = tc.main_checkout() / "build-ref"
CONFIG = TOOLS / "local.json"
EXE, MAP = BUILD / "LEGORacers2.exe", BUILD / "LEGORacers2.map"
BIN = TOOLS / "llvm-mingw" / "bin"

# Functions the harness replaces (movie player, time-stamp reads): the original's address, our linker symbol.
TAPS = {"debugwrite": (0x4ab310, "__Z17WriteErrorMessagePKci"), "movieplay": (0x499500, "__Z13PlayMovieFilePKci"),
        "tscpush": (0x4b2b90, "__ZN8cMDTimer11StartTimingEv"), "tscpop": (0x4b2bc0, "__ZN8cMDTimer10StopTimingEv"),
        "tscread": (0x4b2c00, "__ZN8cMDTimer20ReadTimeStampCounterEv")}
# Globals the state traces start from: the original's address, size, our symbol.
GLOBALS = [(0x5543f8, 0x1000, "_gTheGameManager"), (0x53e3c0, 4, "_gpRaceData"),
           (0x679e94, 4, "__ZZN7cRandom16GetRandomWrapperEvE11pRandomWrap")]
FRAMES = {"race": 3600, "menu": 600}  # default --frames (else the scenario's own length at 30 frames a second)


def die(msg):
    print(f"port: {msg}")
    sys.exit(2)


def config():
    c = json.loads(CONFIG.read_text()) if CONFIG.exists() else {}
    c.setdefault("shared", os.environ.get("LR2_SHARED") or str(tc.main_checkout()))
    c.setdefault("game", os.environ.get("LR2_GAME_EXE") or r"C:\Program Files (x86)\LEGO Media\LEGO Racers 2\LEGO Racers 2.exe")
    return c


def cmd_setup(a):
    c = json.loads(CONFIG.read_text()) if CONFIG.exists() else {}
    if a.shared:
        c["shared"] = str(Path(a.shared).resolve())
    if a.game:
        c["game"] = str(Path(a.game).resolve())
    TOOLS.mkdir(exist_ok=True)
    CONFIG.write_text(json.dumps(c, indent=1) + "\n")
    print(CONFIG.read_text())
    return 0


def build(args=()):
    missing = [n for n in tc.TOOLS if not tc.installed(n)]
    if missing:
        die(f"toolchain incomplete ({', '.join(missing)}): python -I tools/fetch_portable_toolchain.py")
    ninja = TOOLS / "ninja" / "ninja.exe"
    if not (BUILD / "build.ninja").exists():
        p = subprocess.run([str(TOOLS / "cmake/bin/cmake.exe"), "-S", str(ROOT / "port"), "-B", str(BUILD), "-G", "Ninja",
                            f"-DCMAKE_MAKE_PROGRAM={ninja.as_posix()}", f"-DLLVM_MINGW={(TOOLS / 'llvm-mingw').as_posix()}",
                            f"-DCMAKE_TOOLCHAIN_FILE={(ROOT / 'port/toolchain.cmake').as_posix()}",
                            f"-DDX8SDK_DIR={(Path(config()['shared']) / 'tools/dx8sdk').as_posix()}"],
                           capture_output=True, text=True)
        if p.returncode:
            print(p.stdout[-1500:] + p.stderr[-3000:])
            return 1
    jobs = [] if any(x.startswith("-j") for x in args) else [f"-j{max(1, (os.cpu_count() or 4) * 3 // 4)}"]
    p = subprocess.run([str(ninja), "-C", str(BUILD), *jobs, *args], capture_output=True, text=True, errors="replace")
    if p.returncode:
        lines = [l for l in p.stdout.splitlines() if not re.match(r"\[\d+/\d+\] Building", l)]
        print("\n".join(lines[:80]))
    return 1 if p.returncode else 0


def our_symbols():
    out = {}
    for l in MAP.read_text(errors="replace").splitlines():
        m = re.match(r"\s*000\d:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8,16})\s", l)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


def translate(expr, syms):
    """A trace / probe expression in the original's addresses ("A>OFF>OFF;B") in ours."""
    parts = []
    for part in expr.split(";"):
        head, *rest = part.split(">")
        a = int(head, 16)
        hit = [(o, s) for o, n, s in GLOBALS if o <= a < o + n]
        if not hit or hit[0][1] not in syms:
            die(f"no counterpart of {head} in our exe: add it to GLOBALS in tools/port.py")
        parts.append(">".join([f"{syms[hit[0][1]] + a - hit[0][0]:#x}", *rest]))
    return ";".join(parts)


def symbolize(addrs):
    p = subprocess.run([str(BIN / "llvm-symbolizer.exe"), f"--obj={EXE}", "--demangle", "--relative-address=false",
                        "--output-style=LLVM", "--basenames", "--inlines", *[hex(a) for a in addrs]], capture_output=True, text=True)
    return [" <- ".join(b.splitlines()[k] + " " + ":".join(b.splitlines()[k + 1].split(":")[:-1])
                        for k in range(0, len(b.splitlines()) - 1, 2)) for b in p.stdout.strip().split("\n\n")]


def cmd_addr(a):
    for x, s in zip(a.addr, symbolize([int(x, 16) for x in a.addr])):
        print(f"{x}  {s}")
    return 0


class Run:
    """One scripted launch of the original (ours=False) or our exe, with the state trace read while it runs."""

    def __init__(self, rt, scenario, ours, a):
        self.rt, self.scenario, self.ours, self.a = rt, scenario, ours, a
        saved = dict(os.environ)
        rt.PROBE, rt.EXPECT, rt.FRAMES = "", [], None
        rt.set_headless(not a.real_display)
        self.timeout = rt.scenario_env(scenario)
        self.env = dict(os.environ)
        self.args = list(rt.GAME_ARGS)
        self.frames = a.frames or FRAMES.get(scenario) or self.timeout * 30
        import rtstate
        self.rs = rtstate
        self.fields = rtstate.race_fields()
        os.environ.clear()
        os.environ.update(saved)
        spec = rtstate.spec_text(self.fields)
        self.exe = str(EXE) if ours else config()["game"]
        h = hashlib.sha1()
        for f in ("hook/hookmain.cpp", "hook/nulld3d8.cpp", "hook/launcher.cpp"):
            h.update((ROOT / f).read_bytes())
        if not a.real_display:
            h.update(rt.D3D_CAPTURE.read_bytes())
        keys = {k: v for k, v in self.env.items() if k.startswith("LR2HOOK_") and k != "LR2HOOK_D3DDATA"}
        h.update(f"{sorted(keys.items())}|{self.args}|{spec}|{a.every}|{a.real_display}".encode())
        self.key = f"{scenario}-{h.hexdigest()[:12]}"
        self.spec = spec

    def start(self):
        rt = self.rt
        n = hashlib.sha1(f"{self.key}{self.ours}{os.getpid()}{time.time()}".encode()).hexdigest()[:8]
        self.dir = BUILD / "runs" / f"{self.scenario}-{'ours' if self.ours else 'orig'}"
        shutil.rmtree(self.dir, ignore_errors=True)
        self.dir.mkdir(parents=True)
        # An empty "My Documents" for this run: nothing the game saves reaches the user's. Short path: 128-byte buffer.
        self.docs = REF / "d" / n
        (self.docs / "Games/LEGO Racers 2/Saved Games").mkdir(parents=True)
        syms = our_symbols() if self.ours else {}
        spec, taps = self.spec, []
        if self.ours:
            spec = "".join(f"{x} {translate(e, syms)} {c}\n" for x, e, c in (l.split() for l in spec.splitlines()))
        for k, (o, s) in TAPS.items():
            v = syms.get(s) if self.ours else o
            if v:
                taps.append(f"{k} {v:08x}")
            else:
                die(f"{s} is not in the map: fix TAPS in tools/port.py")
        (self.dir / "trace.spec").write_text(spec)
        (self.dir / "taps.txt").write_text("\n".join(taps) + "\n")
        env = dict(self.env, LR2HOOK_LOG=str(self.dir / "tap.log"), LR2TAP_SYMS=str(self.dir / "taps.txt"),
                   LR2HOOK_TRACE=str(self.dir / "trace.spec"), LR2HOOK_TRACEOUT=str(self.dir / "trace.txt"),
                   LR2HOOK_TRACE_EVERY=str(self.a.every), LR2HOOK_STOPFRAME=str(self.frames), LR2HOOK_DOCS=str(self.docs))
        env["PATH"] = str(BIN) + os.pathsep + env["PATH"]
        for k, heads in (("LR2HOOK_AUTOSTEER", ("LR2HOOK_STEER_AT", "0x554450;0x554474>0x58;0x554474>0x64>0x140")),
                         ("LR2HOOK_ACTIONS", ("LR2HOOK_ACT_AT", "0x554450;0x55447c>0x58;0x55447c>0x64;0x53e3c0>0xc"))):
            if self.ours and k in env:
                env[heads[0]] = translate(heads[1], syms)
        cmd = [str(BUILD / "lr2launch.exe"), "--timeout", str(60 + self.frames // 10), "--result", str(self.dir / "result.txt"),
               "--lockwait", str(rt.SLOT_WAIT), "--slots", str(rt.SLOTS), "--cwd", str(Path(config()["game"]).parent),
               "--dll", str(BUILD / "lr2tap.dll"), "--close", "10", self.exe, *self.args]
        self.t0 = time.time()
        self.p = subprocess.Popen(cmd, env=env, stdout=open(self.dir / "launcher.txt", "w"), stderr=subprocess.STDOUT)

    def rows(self):
        """Yield the trace's lines (frame, values) as the game writes them."""
        path, buf, pos = self.dir / "trace.txt", b"", 0
        while True:
            done = self.p.poll() is not None
            if path.exists():
                with open(path, "rb") as f:
                    f.seek(pos)
                    d = f.read()
                pos += len(d)
                *lines, buf = (buf + d).split(b"\n")
                for l in lines:
                    yield l.decode().split()
            if done:
                return
            time.sleep(0.1)

    def finish(self, stop=False):
        if stop:
            self.p.kill()  # its job object ends the game too
        self.p.wait()
        self.wall = time.time() - self.t0
        r = {"outcome": "STOPPED", "exc": []} if stop else self.rt.parse_result(self.dir / "result.txt")
        for _ in range(20):
            shutil.rmtree(self.docs, ignore_errors=True)
            if not self.docs.exists():
                break
            time.sleep(0.1)
        return r


def reference(run):
    """The original's trace of this scenario: cached lines, or a new run."""
    f = REF / f"{run.key}.txt"
    if f.exists() and not run.a.fresh:
        rows = [l.split() for l in f.read_text().splitlines()]
        if rows and int(rows[-1][0]) >= run.frames - run.a.every - 1:
            return rows, None
    run.start()
    rows = list(run.rows())
    r = run.finish()
    if r["outcome"] != "ALIVE" or not rows or int(rows[-1][0]) < run.frames - run.a.every - 1:
        return None, f"the ORIGINAL failed: {r['outcome']}, last frame {rows[-1][0] if rows else 'none'} (see {run.dir})"
    REF.mkdir(exist_ok=True)
    f.write_text("\n".join(" ".join(x) for x in rows) + "\n")
    return rows, None


def show(h, t, rs):
    v = rs._dec(h, t)
    return f"{v:.9g}" if t == "f" and v is not None else str(v)


def check(scenario, ref_run, run, a):
    """-> (exit code, report)"""
    out = []
    with concurrent.futures.ThreadPoolExecutor(1) as ex:  # a missing reference is recorded while ours runs
        fut = ex.submit(reference, ref_run)
        cached = (REF / f"{ref_run.key}.txt").exists() and not a.fresh
        ref, err = fut.result()
        if err:
            return 2, f"{scenario}: {err}"
        if not cached:
            out.append(f"  (recorded the original's trace: {ref_run.wall:.1f} s)")
        run.start()
        cols = run.rs.columns(run.fields)
        skip = [run.rs._ignore(n) for n, _ in cols]
        n, last, diffs, short = 0, -1, {}, False
        rows = run.rows()
        for row in rows:
            if n >= len(ref) or int(row[0]) > run.frames:
                break
            if row[0] != ref[n][0]:
                diffs["(frame number)"] = (int(row[0]), ref[n][0], row[0], 0)
                short = True
                break
            if row[2:] != ref[n][2:]:
                for i, (x, y) in enumerate(zip(ref[n][2:], row[2:])):
                    if x != y and not skip[i] and cols[i][0] not in diffs:
                        t = cols[i][1]
                        diffs[cols[i][0]] = (int(row[0]), show(x, t, run.rs), show(y, t, run.rs), i)
                if diffs and not a.full:
                    short = True
                    break
            last = int(row[0])
            n += 1
        if not short:
            for _ in rows:
                pass
        r = run.finish(stop=short)
    cpu = f", game CPU {r['cpu_ms'] / 1000:.1f} s" if "cpu_ms" in r else ""
    want = min(run.frames, int(ref[-1][0]))
    crash = [e for e in r["exc"] if e.get("unhandled")] or (r["exc"][-1:] if r["outcome"] not in ("ALIVE", "STOPPED") else [])
    ended = not diffs and last < want - a.every
    bad_exit = r.get("close", {}).get("state") not in (None, "CLEAN") and r["outcome"] == "ALIVE"
    ok = not (diffs or crash or ended or bad_exit)
    out.insert(0, f"{scenario}: {'PASS' if ok else 'FAIL'}  {n} samples equal to the original up to frame {last} of {want}; "
                  f"{run.wall:.1f} s{cpu}" + ("" if r["outcome"] in ("ALIVE", "STOPPED") else f"; {r['outcome']}")
                  + (f"; exit {r['close']['state']}" if "close" in r else ""))
    for name, (f, x, y, _) in sorted(diffs.items(), key=lambda kv: (kv[1][0], kv[1][3]))[:40]:
        out.append(f"  frame {f}: {name}: original {x}, ours {y}")
    for e in crash[:2]:
        stack = [e["eip"]] + [s - 1 for s in e.get("stack", [])[:14]]
        kind = f" ({'write to' if e['info0'] else 'read of'} {e['info1']:#x})" if e["code"] == 0xC0000005 else ""
        out.append(f"  exception {e['code']:#x}{kind} at:")
        out += [f"    {x:#x}  {s}" for x, s in zip(stack, symbolize(stack))]
    if ended and not crash:
        out.append(f"  the run ended early; launcher and tap logs in {run.dir}")
    return 0 if ok else 1, "\n".join(out)


def cmd_check(a):
    os.environ["LR2_SHARED"] = config()["shared"]
    os.environ["LR2_GAME_EXE"] = config()["game"]
    import rt
    ok, msg = rt.disc_state()
    if not ok:
        die(msg)
    if not a.real_display and not rt.D3D_CAPTURE.exists():
        die(f"no {rt.D3D_CAPTURE}: port.py setup --shared DIR, or use --real-display")
    with concurrent.futures.ThreadPoolExecutor(4) as ex:  # Run() edits os.environ: build the runs one by one
        futs = []
        for s in dict.fromkeys(a.scenario or ["race"]):
            if s not in rt.SCENARIOS:
                die(f"unknown scenario {s}: {' '.join(rt.SCENARIOS)}")
            futs.append(ex.submit(check, s, Run(rt, s, False, a), Run(rt, s, True, a), a))
        rcs = []
        for f in futs:
            rc, text = f.result()
            print(text, flush=True)
            rcs.append(rc)
    return max(rcs)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = p.add_subparsers(dest="cmd", required=True)
    b = sp.add_parser("build")
    b.add_argument("args", nargs=argparse.REMAINDER)
    for name in ("gate", "check"):
        c = sp.add_parser(name)
        if name == "check":
            c.add_argument("scenario", nargs="*")
        else:
            c.set_defaults(scenario=["race"])
        c.add_argument("--frames", type=int)
        c.add_argument("--every", type=int, default=1)
        c.add_argument("--full", action="store_true")
        c.add_argument("--fresh", action="store_true")
        c.add_argument("--real-display", action="store_true")
    s = sp.add_parser("setup")
    s.add_argument("--shared")
    s.add_argument("--game")
    ad = sp.add_parser("addr")
    ad.add_argument("addr", nargs="+")
    a = p.parse_args()
    if a.cmd == "build":
        return build(a.args)
    if a.cmd == "gate":
        t0 = time.time()
        if build():
            return 1
        print(f"build: ok ({time.time() - t0:.1f} s)", flush=True)
    return {"gate": cmd_check, "check": cmd_check, "setup": cmd_setup, "addr": cmd_addr}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
