"""The 64-bit build against the 32-bit one: both run the same scripted, fixed-step replay (platform/Replay.h) and write
the game state of every frame; this compares the two, bit for bit. The harness (tools/port.py check) cannot drive a
64-bit exe; the 32-bit build is what it holds to the original.

  python tools/port_replay.py [SCENARIO ...]   menu, race, adventure and demo by default; keys and lengths as tools/rt.py's
      --frames N     stop after frame N
      --only x64|x86|linux   run one build only (does it run?)
      --sides A,B    which two builds to compare (default x86,x64; linux: the native one of tools/linux.py)
      --shot N,N     dump those frames of each run as BMPs (the SDL backend) into <build>/replay/shots/<scenario>/ and
                     compare the two runs' pictures: the draws
      --reuse        take a side's last run, if it finished and its exe, the scenario and the frames are the same
      --present      Linux: draw every frame, and show it in the window, as in play
      --twice        run the 32-bit build against itself (is the replay deterministic?)

On Linux the Windows exes run under Wine (WINEPREFIX and DISPLAY as PORTING.md "Linux"); the x64 one needs a 64-bit Wine.

Build first: tools/port.py build, tools/port.py --x64 build, tools/linux.py build. Exit 0 equal, 1 different or crashed,
2 could not run.
Every scenario of tools/rt.py: save fixtures are copied into the run's user directory, autosteer and scripted actions
are done by the replay itself (platform/Replay.h). `all` = every scenario."""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import memcap
import port

BUILDS = {"x86": ROOT / "build-port", "x64": ROOT / "build-port-x64", "linux": ROOT / "build-linux"}
PROGRAM = {"linux": "LEGORacers2"}
MEMORY_MB = 2048 if os.name == "nt" else 6144  # Linux: with the software Vulkan driver's own
FRAMES = {"menu": 600, "race": 3600}
RACER = (["lastpos.x", "lastpos.y", "lastpos.z", "cp", "nextcp", "cpdist", "cpdir.x", "cpdir.y", "cpdir.z", "cpdirvalid",
          "lap", "laps", "lappos", "flags", "place"]
         + [f"rot.{c}" for c in "xyzw"] + [f"{v}.{c}" for v in ("pos", "vel", "angvel") for c in "xyz"])
HEAD = ["frame", "mode", "racestate", "rng", "rng1", "rng2", "rng3", "nracers"]
COSMETIC = {"rng1", "rng3"}  # tools/rtstate.py: never compared


PLAYER = ["racetype", "world", "track", "foyerstate", "actionsdone"] + [f"car.rot.{c}" for c in "xyzw"] + [
    f"car.{v}.{c}" for v in ("pos", "vel", "angvel") for c in "xyz"]


def column(i, row):
    if "S" in row and i >= row.index("S"):
        return "sound"
    mark = row.index("P") if "P" in row else len(row)
    if i > mark:
        return PLAYER[i - mark - 1]
    if i < len(HEAD):
        return HEAD[i]
    r, k = divmod(i - len(HEAD), len(RACER))
    return f"r{r}.{RACER[k]}"


def run(arch, scenario, keys, frames, tag, extra, shot=None, reuse=False, present=False, user=None):
    """user: an existing folder for saves and LR2.cfg, kept afterwards (default: a new one, removed)."""
    exe = BUILDS[arch] / PROGRAM.get(arch, "LEGORacers2.exe")
    windows = arch != "linux"
    path = port.win if windows else str  # as the program sees it
    if not exe.exists():
        port.die(f"no {exe}: build it first")
    out = BUILDS[arch] / "replay" / f"{scenario}{tag}.txt"
    out.parent.mkdir(parents=True, exist_ok=True)
    stamp = out.with_suffix(".key")
    key = repr((hashlib.sha256(exe.read_bytes()).hexdigest(), keys, frames, shot, port.config()["game"], sorted(extra.items())))
    if reuse and stamp.exists() and stamp.read_text() == key:
        rows = [l.split() for l in out.read_text().splitlines() if l[:1].isdigit()]
        print(f"  {arch}: {len(rows)} frames, from its last run")
        return rows, True
    stamp.unlink(missing_ok=True)
    out.unlink(missing_ok=True)
    keep = user
    user = user or Path(tempfile.mkdtemp(prefix="lr2r"))  # saves and LR2.cfg; short: the game's path buffers hold 128 bytes
    argv = port.windows_command([str(exe)]) if windows else [str(exe)]
    env = dict(os.environ, LR2_REPLAY=path(out), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(frames),
               LR2_USER_DIR=path(user), LR2_GFX="sdl", SDL_AUDIO_DRIVER="dummy")
    for ours, theirs in (("LR2_REPLAY_STEER", "LR2HOOK_AUTOSTEER"), ("LR2_REPLAY_ACTIONS", "LR2HOOK_ACTIONS")):
        env.pop(ours, None)
        if theirs in extra:
            env[ours] = path(extra[theirs])
    if "LR2_REPLAY_MOVIES" in extra:
        env["LR2_REPLAY_MOVIES"] = extra["LR2_REPLAY_MOVIES"]
    if "LR2_SAVES" in extra:
        fixture = Path(port.config()["shared"]) / "build-hook" / "rtsaves" / extra["LR2_SAVES"]
        if not (fixture / "GameSave").is_file():
            port.die(f"no save fixture {fixture} (local only; how to make one: PORTING.md, The save fixture)")
        saves = user / "Games" / "LEGO Racers 2" / "Saved Games"
        shutil.copytree(fixture, saves)
    if shot:
        shots = shot_dir(arch, scenario, tag)
        shutil.rmtree(shots, ignore_errors=True)
        shots.mkdir(parents=True)
        env.update(LR2_FRAMEDUMP=shot, LR2_FRAMEDUMP_DIR=path(shots))
    if port.LINUX and (present or arch == "asan"):  # asan: the drawing is what it checks
        env["LR2_REPLAY_SHOWN"] = "1"  # a window that is never shown gets no pictures to draw into
    elif port.LINUX:
        env["LR2_GFX_NOPRESENT"] = "1"  # only the dumped frames are drawn: a software Vulkan driver takes all processors
        env.setdefault("LP_NUM_THREADS", "4")
    t0 = time.time()
    try:  # never uncapped: a 64-bit runaway allocation takes the machine (tools/memcap.py)
        p = memcap.run([*argv, "/windowed", *port.OUR_ARGS], timeout=60 + frames // 20, mb=MEMORY_MB,
                       cwd=Path(port.config()["game"]).parent, env=env)
        code = "timeout" if p.timed_out else p.returncode
    finally:
        if not keep:
            shutil.rmtree(user, ignore_errors=True)
    lines = out.read_text().splitlines() if out.exists() else []
    rows = [l.split() for l in lines if l[:1].isdigit()]
    ok = code == 0 and lines and lines[-1].startswith("end ")
    modes = []
    for r in rows:
        if len(r) > 1 and (not modes or modes[-1] != r[1]):
            modes.append(r[1])
    print(f"  {arch}: {len(rows)} frames, game modes {' '.join(modes)}, {time.time() - t0:.1f} s, peak {p.peak_mb} MB"
          + ("" if ok else f": DID NOT FINISH (exit {code if isinstance(code, str) else hex(code & 0xffffffff)})"))
    if extra.get("LR2HOOK_ACTIONS") and rows and "P" in rows[-1][:-5]:  # (a crash cuts the last row short)  # a teleport or weapon that never happened tests nothing
        want = sum(l.startswith(("teleport", "weapon")) for l in Path(extra["LR2HOOK_ACTIONS"]).read_text().splitlines())
        print(f"    scripted actions done: {int(rows[-1][rows[-1].index('P') + 5], 16)} of {want}")
    for l in lines:
        if l.startswith("fail "):
            print(f"    {l}")
        if l.startswith("crash "):
            head, _, stack = l.partition(" stack ")
            print(f"    {head}")
            symbolize(exe, stack.split()[:14])
    if ok:
        stamp.write_text(key)
    return rows, ok


def shot_dir(arch, scenario, tag):
    return BUILDS[arch] / "replay" / "shots" / (scenario + tag)


def compare_shots(dirs):
    a, b = ({p.name: p.read_bytes() for p in d.glob("*.bmp")} for d in dirs)
    bad = []
    for n in sorted(a.keys() | b.keys()):
        x, y = a.get(n), b.get(n)
        if x is None or y is None:
            bad.append(f"{n} (only one run)")
        elif x != y:
            bad.append(f"{n} ({sum(x[i:i + 3] != y[i:i + 3] for i in range(54, min(len(x), len(y)), 3))} pixels)")
    print(f"  pictures: {len(a)} compared, " + ("DIFFERENT: " + ", ".join(bad) if bad else "equal"))
    return not bad


def symbolize(exe, addrs):
    p = subprocess.run([port.native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={exe}", "--demangle", "--output-style=LLVM",
                        "--basenames", "--inlines", *[f"0x{a}" for a in addrs]], capture_output=True, text=True)
    for a, block in zip(addrs, p.stdout.strip().split("\n\n")):
        l = block.splitlines()
        where = " <- ".join(f"{l[k]} {l[k + 1].rsplit(':', 1)[0]}" for k in range(0, len(l) - 1, 2))
        print(f"      {a}  {where}")


def compare(a, b, names, goal=None):
    for x, y in zip(a, b):
        if x == y:
            continue
        bad = [i for i in range(max(len(x), len(y)))
               if column(i, x) not in COSMETIC and (x[i:i + 1] != y[i:i + 1])]
        if bad:
            print(f"  DIFFERENT first at frame {x[0]}:")
            for i in bad[:12]:
                print(f"    {column(i, x)}: {names[0]} {x[i] if i < len(x) else '-'}, {names[1]} {y[i] if i < len(y) else '-'}")
            return False
    n = min(len(a), len(b))
    modes = {int(r[1], 16) for r in a[:n] if len(r) > 1}
    if not n or goal is not None and goal not in modes:
        print(f"  NOTHING CHECKED: {n} frames, game mode {goal} never reached (modes {sorted(modes)})"
              + ("\n    a new Wine prefix? without the disc check's key and drive the game waits at \"insert the CD\" (PORTING.md \"Linux\")"
                 if port.LINUX and modes == {0} else ""))
        return False
    raced = sum(len(r) > 7 and r[7] != "0" for r in a[:n])
    print(f"  equal: {n} frames ({raced} with racers)" + ("" if len(a) == len(b) else f"; lengths {len(a)} / {len(b)}"))
    return len(a) == len(b)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenario", nargs="*")
    ap.add_argument("--frames", type=int)
    ap.add_argument("--only", choices=list(BUILDS))
    ap.add_argument("--sides", default="x86,x64")
    ap.add_argument("--present", action="store_true")
    ap.add_argument("--reuse", action="store_true")
    ap.add_argument("--twice", action="store_true")
    ap.add_argument("--shot", help="frames to dump, comma separated")
    a = ap.parse_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    worst = 0
    names = list(rt.SCENARIOS) if a.scenario == ["all"] else a.scenario or ["menu", "race", "adventure", "demo"]
    for name in names:
        if name not in rt.SCENARIOS:
            port.die(f"unknown scenario {name}")
        keys = rt.SCENARIOS[name][1]
        frames = a.frames or FRAMES.get(name) or rt.SCENARIOS[name][2] * 30
        print(f"{name}:", flush=True)
        sides = [(a.only, "")] if a.only else [("x86", ""), ("x86", "-again")] if a.twice else [(s, "") for s in a.sides.split(",")]
        got = [run(arch, name, keys, frames, tag, rt._SCENARIO_ENV.get(name, {}), a.shot, a.reuse, a.present) for arch, tag in sides]
        ok = all(g[1] for g in got)
        if len(got) == 2:
            goal = None if a.frames else port.target_mode(rt, name)
            ok = compare(got[0][0], got[1][0], [s[0] + s[1] for s in sides], goal) and ok
            if a.shot:
                ok = compare_shots([shot_dir(arch, name, tag) for arch, tag in sides]) and ok
        worst = max(worst, 0 if ok else 1)
    return worst


if __name__ == "__main__":
    sys.exit(main())
