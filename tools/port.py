#!/usr/bin/env python3
"""Portable build: build it, run it, and compare its behaviour with the original exe, frame by frame. See PORTING.md.

  python tools/port.py build [ninja args]      configure if needed, incremental build in build-port/
  (Linux: PORTING.md "Linux"; gate leaves `resolution` out and runs the SDL GPU check on `options`.)
  python tools/port.py gate                    THE CHECK: build x87 and SSE2, `check race builder options adventure` on each,
                                               and on x87 `check menu builder options highsound resolution
                                               --draws --sound`, on SSE2 `check resolution` on the SDL GPU backend and a movie's picture on it.
                                               Exit 0 pass, 1 fail, 2 could not run
  python tools/port.py check [SCENARIO ...]    scripted, fixed-clock, headless runs (tools/rt.py SCENARIOS: race, menu,
                                               builder, pause, weapons ...) in parallel; the game state of every frame is
                                               compared with the original's and a run ends at its first different frame
      --frames N        stop after N presented frames       --every N   compare every Nth frame (default 1)
      --full            do not stop at the first difference: list the first difference of each field
      --fresh           run the original again instead of using its cached trace
      --real-display    use the real Direct3D (window on the desktop) instead of the null device
      --draws           also compare every frame's draw calls (state, transforms, vertices, textures in effect)
      --sound           also compare the sound calls (a headless run always uses a silent stand-in for DirectSound)
  python tools/port.py draws [SCENARIO] --frame N    the draw calls of one frame of both exes, as a text diff
  python tools/port.py state [SCENARIO] --frame N    the game objects of one frame of both exes: the members that differ
      --exact           transforms and vertices as hex (last-bit differences)
  python tools/port.py shots [SCENARIO] --at S,S     screenshots of both exes on the real display, into build-port*/runs/
  python tools/port.py frames [SCENARIO] --at N,N,mN [--gfx sdl] [--base d3d8]
                                               our exe twice on the real display with two graphics backends: the back
                                               buffer at those frames (mN: the Nth movie picture) is dumped and compared
                                               (pixels differing, largest difference), into build-port*/frames/
  python tools/port.py calls [SCENARIO] --frame N --io   function tests: which functions give other outputs for equal inputs
  python tools/port.py calls [SCENARIO] --frame N    where does the drift that shows in frame N come from? Records the calls
                                               of all annotated functions (this + arguments) in both exes, finds the
                                               first frame with floats that differ in the last digits, and lists those calls
  python tools/port.py addr 0xADDR ...         function and source line of addresses of our exe
  python tools/port.py setup --shared DIR [--game EXE]   once per machine: where the Direct3D
                                               capture (DIR/build-hook/d3d8_capture.txt) and the original exe are

The harness is lr2tap.dll + lr2launch.exe (hook/, built with the game): no original code is changed on disk and no game
data is copied. --x87 (any command) builds and checks the x87 build in build-port-x87/ instead. The original's traces are cached in build-ref/ of the main checkout (git-ignored)."""
import argparse
import bisect
import collections
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc
import netplay_build
import online
import port_resources

TOOLS = tc.DEST
if "--x87" in sys.argv:  # the x87 build (bit-exact with the original) instead of the SSE2 one
    sys.argv.remove("--x87")
    os.environ["LR2_X87"] = "1"  # also for the tools that import this file again
X87 = bool(os.environ.get("LR2_X87"))
ROLLBACK = bool(os.environ.get("LR2_ROLLBACK_BUILD"))  # tools/rollback.py
if "--x64" in sys.argv:  # the x86_64 build (SDL GPU only; the harness cannot drive it: tools/port_replay.py)
    sys.argv.remove("--x64")
    os.environ["LR2_X64"] = "1"
X64 = bool(os.environ.get("LR2_X64"))
BUILD = ROOT / (("build-port-x64" if X64 else "build-port-x87" if X87 else "build-port") + ("-rollback" if ROLLBACK else ""))
REF = tc.main_checkout() / "build-ref"
CONFIG = Path(os.environ.get("LR2_CONFIG") or TOOLS / "local.json")  # per worktree: set LR2_CONFIG
EXE, MAP = BUILD / "LEGORacers2.exe", BUILD / "LEGORacers2.map"
BIN = TOOLS / "llvm-mingw" / "bin"

# Functions the harness replaces: the original's address, our linker symbol. The original's clock is its time-stamp reads;
# ours is the platform layer (platform/Platform.h).
TAPS = {"zalloc": (0x4a41d0, "__ZN13cMemorySystem14InternalMallocEjj"),
        "debugwrite": (0x4ab310, "__Z17WriteErrorMessagePKci"), "movieplay": (0x499500, "__Z13PlayMovieFilePKci"),
        "tscpush": (0x4b2b90, None), "tscpop": (0x4b2bc0, None), "tscread": (0x4b2c00, None),
        "p_ms": (None, "__ZN8Platform12MillisecondsEv"), "p_counter": (None, "__ZN8Platform7CounterEv"),
        "p_frequency": (None, "__ZN8Platform16CounterFrequencyEv"), "p_delay": (None, "__ZN8Platform5DelayEj"),
        "p_addtimer": (None, "__ZN8Platform8AddTimerEjPFvPvES0_"), "p_removetimer": (None, "__ZN8Platform11RemoveTimerEi"),
        "p_visible": (None, "__ZN8Platform13WindowVisibleEv"),
        "p_keys": (None, "__ZN8Platform12ReadKeyboardEPh"), "p_mouse": (None, "__ZN8Platform9ReadMouseEPNS_6sMouseE"),
        "p_keyhit": (None, "__ZN8Platform6KeyHitEi"), "p_padcount": (None, "__ZN8Platform12GamepadCountEv"),
        "p_userpath": (None, "__ZN8Platform8UserPathEPci"),
        "p_frame": (None, "__ZN3gfx13FrameBoundaryEm"),
        "p_sound": (None, "__ZN8Platform11SoundCreateEPP13IDirectSound8")}
# The original's window with frame is 640 x 480, which leaves this much for the picture (Windows 10 / 11, 100% frames);
# ours makes the picture the size asked for, so ask for the same one.
# /stretch: 630 x 447 is not 4:3, and the widescreen picture (src/Engine/Render/Screen Shape.h) is not the original's.
OUR_ARGS = ["/width", "630", "/height", "447", "/stretch"]
# Full screen: the original's size when nothing was chosen (ours would take the desktop's).
FULL_ARGS = ["/width", "640", "/height", "480", "/bpp", "16", "/stretch"]
FRAME = (10, 33)  # window size minus picture size, for the sizes the original takes from a saved LR2.cfg


def our_args(saves):
    """OUR_ARGS, or the picture of the window the save fixture's LR2.cfg (magic, width, height, depth) asks for."""
    cfg = saves / "LR2.cfg" if saves else None
    if not cfg or not cfg.exists():
        return OUR_ARGS
    _, w, h, _ = struct.unpack("<4I", cfg.read_bytes()[:16])
    return ["/width", str(w - FRAME[0]), "/height", str(h - FRAME[1]), "/stretch"]


# Globals the state traces start from: the original's address, size, our symbol.
GLOBALS = [(0x5543f8, 0x1000, "_gTheGameManager"), (0x53e3c0, 4, "_gpRaceData"),
           (0x679e94, 4, "__ZZN7cRandom16GetRandomWrapperEvE11pRandomWrap")]
# cObjectList::ppMainpObjectList and NumOfWorldObjects, for the object part of the trace (tools/rtobjects.py).
OBJECT_LIST = [(0x5499b0, "__ZN11cObjectList17ppMainpObjectListE"), (0x578bf8, "__ZN11cObjectList17NumOfWorldObjectsE")]
GATE = ("race", "builder", "options", "adventure")  # port.py gate; side by side, the race decides the wall time
LOGS = {"draws": "LR2HOOK_DRAWHASH", "sound": "LR2HOOK_SOUNDLOG"}  # check --draws / --sound
GATE_PICTURES = ("menu", "builder", "options", "highsound", "resolution")
SDL_SCENARIO = "resolution"  # of check_sdl: long enough for its frames, and a device reset on the way
if os.name != "nt":  # Wine: the original leaves at once in full screen (PORTING.md "Linux")
    GATE_PICTURES, SDL_SCENARIO = GATE_PICTURES[:-1], "options"
STALL = 30  # seconds without a new frame = a hang
MOVIE_STALL = 180  # `boot` plays every movie (under two minutes) on the wall clock, and no state is traced meanwhile
FRAMES = {"race": 3600, "menu": 600}  # default --frames (else the scenario's own length at 30 frames a second)


# Linux cross-builds with a Linux llvm-mingw and the system's cmake and ninja, and runs the Windows exes under Wine
# (WINEPREFIX and DISPLAY are the caller's; PORTING.md "Linux").
LINUX = os.name != "nt"


def native(path):
    """A program of the toolchain (`path` below toolchain/, without .exe); on Linux cmake and ninja are the system's."""
    if not LINUX:
        return str(TOOLS / f"{path}.exe")
    return str(TOOLS / path) if path.startswith("llvm-mingw") else Path(path).name


def win(path):
    """`path` as a Windows program under test sees it."""
    return "Z:" + str(path).replace("/", "\\") if LINUX else str(path)


def windows_command(cmd):
    return ["wine", *cmd] if LINUX else cmd


def use_build(x87):
    global X87, BUILD, EXE, MAP
    X87, BUILD = x87, ROOT / ("build-port-x87" if x87 else "build-port")
    EXE, MAP = BUILD / "LEGORacers2.exe", BUILD / "LEGORacers2.map"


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


def cmake(src, out, *defs):
    """Configure `src` into the build directory `out`. -> the failed process, or None"""
    p = subprocess.run([native("cmake/bin/cmake"), "-S", str(src), "-B", str(out), "-G", "Ninja",
                        f"-DCMAKE_MAKE_PROGRAM={shutil.which('ninja') if LINUX else (TOOLS / 'ninja/ninja.exe').as_posix()}",
                        f"-DLLVM_MINGW={(TOOLS / 'llvm-mingw').as_posix()}",
                        f"-DCMAKE_TOOLCHAIN_FILE={(ROOT / 'port/toolchain.cmake').as_posix()}",
                        f"-DLR2_ARCH={'x86_64' if X64 else 'i686'}", *defs],
                       capture_output=True, text=True, errors="replace")
    return p if p.returncode else None


def jobs(args=()):
    n = os.environ.get("LR2_JOBS") or max(1, (os.cpu_count() or 4) * 3 // 4)
    return [] if any(x.startswith("-j") for x in args) else [f"-j{n}"]


# The parts of SDL3 the game does not use yet. A step that starts to use one takes it off this list;
# that builds another library next to the old one.
SDL_OFF = ("RENDER CAMERA POWER SENSOR DIALOG TRAY OPENGL OPENGLES OFFSCREEN "
           "DUMMYVIDEO SHARED TEST_LIBRARY TESTS EXAMPLES").split()


def sdl():
    """The static SDL3 for these options, built from the pinned source the first time (1-2 minutes). One copy serves both
    builds and all worktrees. -> its install directory, or None after printing why"""
    defs = ["-DCMAKE_BUILD_TYPE=Release", "-DSDL_STATIC=ON", "-DSDL_INSTALL=ON",
            f"-DSDL_REVISION={tc.SDL_COMMIT}", *[f"-DSDL_{o}=OFF" for o in SDL_OFF]]
    arch = ["x86_64"] if X64 else []
    key = hashlib.sha1(" ".join([tc.TOOLS[tc.SDL][1], tc.TOOLS["llvm-mingw"][1], *defs, *arch]).encode()).hexdigest()[:10]
    out = TOOLS / f"sdl3-lib-{key}"
    if out.exists():
        return out
    print("building SDL3 (once) ...", flush=True)
    tmp = TOOLS / f".sdl3-{key}-{os.getpid()}"
    p = cmake(TOOLS / tc.SDL, tmp / "build", *defs, f"-DCMAKE_INSTALL_PREFIX={(tmp / 'out').as_posix()}")
    if not p:
        p = subprocess.run([native("ninja/ninja"), "-C", str(tmp / "build"), *jobs(), "install"],
                           capture_output=True, text=True, errors="replace")
    if p.returncode:
        print(p.stdout[-3000:] + p.stderr[-3000:])
        return None
    try:
        (tmp / "out").rename(out)  # whole or not at all
    except OSError:
        if not out.exists():  # else another build was faster
            raise
    shutil.rmtree(tmp, ignore_errors=True)
    return out


DEFS = []  # more -D switches for build(), NAME=ON or OFF: tools/port_asan.py


def build(args=()):
    args = list(args)
    sources = [a for a in args if port_resources.is_source(a)]  # PORT: your copy of the game
    if sources:
        args = [a for a in args if a not in sources]
        port_resources.extract(sources[0])
        if any(not tc.installed(n) for n in tc.TOOLS):  # a first build does the fetching too
            if subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "fetch_portable_toolchain.py")]).returncode:
                return 1
    missing = [n for n in tc.TOOLS if not tc.installed(n)]
    if missing:
        die(f"toolchain incomplete ({', '.join(missing)}): python -I tools/fetch_portable_toolchain.py")
    lib = sdl()
    if not lib:
        return 1
    cache = BUILD / "CMakeCache.txt"
    if port_resources.write(config()["game"], BUILD):
        cache.unlink(missing_ok=True)
    text = cache.read_text(errors="replace") if cache.exists() else ""
    xr = (TOOLS / tc.SDL / "src/video/khronos").as_posix()  # OpenXR's headers (gfx/Vr.cpp)
    wanted = [lib.as_posix(), xr, *(d[2:].replace("=", ":BOOL=") for d in DEFS)]
    if not (BUILD / "build.ninja").exists() or any(w not in text for w in wanted):
        cache.unlink(missing_ok=True)
        p = cmake(ROOT / "port", BUILD, f"-DLR2_X87={'ON' if X87 else 'OFF'}", f"-DSDL3_LIB={lib.as_posix()}",
                  f"-DLR2_ROLLBACK={'ON' if ROLLBACK else 'OFF'}",
                  f"-DLR2_XR_INCLUDE={xr}", *DEFS)
        if p:
            print(p.stdout[-1500:] + p.stderr[-3000:])
            return 1
    netplay_build.write_header(BUILD)
    shutil.copyfile(ROOT / "port/windows/Launcher.cmd", BUILD / "Launcher.cmd")
    p = subprocess.run([native("ninja/ninja"), "-C", str(BUILD), *jobs(args), *args], capture_output=True, text=True,
                       errors="replace")
    if p.returncode:
        lines = [l for l in p.stdout.splitlines() if not re.match(r"\[\d+/\d+\] Building", l)]
        print("\n".join(lines[:80]))
    if p.returncode:
        return 1
    if (BUILD / "LEGORacers2.lldmap").exists():
        wrong = netplay_build.write_ranges(BUILD, BUILD / "LEGORacers2.lldmap")
        if wrong:
            die(wrong)

    def ran(p, what):
        if p and p.returncode:
            die(f"{what} failed\n{p.stdout[-3000:]}{p.stderr[-3000:]}")
    online.build(BUILD, lambda *a: ran(cmake(*a), "cmake"),
                 lambda out: ran(subprocess.run([native("ninja/ninja"), "-C", str(out), *jobs(), "lr2online"], capture_output=True,
                                                text=True, errors="replace"), "building the online library"))
    return 0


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
    p = subprocess.run([native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={EXE}", "--demangle",
                        "--output-style=LLVM", "--basenames", "--inlines", *[hex(a) for a in addrs]], capture_output=True, text=True)
    return [" <- ".join(b.splitlines()[k] + " " + ":".join(b.splitlines()[k + 1].split(":")[:-1])
                        for k in range(0, len(b.splitlines()) - 1, 2)) for b in p.stdout.strip().split("\n\n")]


def cmd_addr(a):
    for x, s in zip(a.addr, symbolize([int(x, 16) for x in a.addr])):
        print(f"{x}  {s}")
    return 0


def object_spec(syms):
    """The hook's object table with one exe's addresses: the original's (syms None) or ours."""
    import rtobjects
    lines = ["list " + " ".join(f"{a if syms is None else syms[s]:x}" for a, s in OBJECT_LIST)]
    for l in rtobjects.TABLE.read_text().splitlines():
        p = l.split()
        if p and p[0] == "class":
            vt = int(p[2], 16)
            if vt and syms is not None:
                v = syms.get(rtobjects.mangled(p[1]))  # a class the linker dropped has no objects either
                vt = v + 8 if v else 0
            l = f"class {p[1]} {vt:x}"
        lines.append(l)
    if syms is not None and os.environ.get("LR2_WITHOUT"):
        lines = without(lines, os.environ["LR2_WITHOUT"].split(","))
    return "\n".join(lines) + "\n"


def without(lines, members):
    """The object table's lines less the dwords of these members ("Class.member"): ours only, for rollback.py --without."""
    import rtobjects
    want = collections.defaultdict(list)
    for m in members:
        cls, name = m.split(".", 1)
        want[cls].append(name)
    drop = {}
    for cls, offsets in rtobjects.names(sorted(want)).items():
        drop[cls] = {o for o, found in offsets.items()
                     if any(p == n or p.startswith((n + "[", n + ".")) for *_, p in found for n in want[cls])}
    if set(want) - {c for c, d in drop.items() if d}:
        die(f"--without: no such member in {sorted(want)}")
    out, cls = [], None
    for l in lines:
        p = l.split()
        if p and p[0] == "class":
            cls = p[1]
        elif p and p[0] == "d" and cls in drop:
            kept = []
            for t in p[1:]:
                m = re.fullmatch(r"(\*?)([0-9a-f]+)(?:-([0-9a-f]+))?(:[0-9a-f]+)?", t)
                first, last = int(m[2], 16), int(m[3] or m[2], 16)
                kept += [f"{m[1]}{o:x}{m[4] or ''}" for o in range(first, last + 1, 4) if o not in drop[cls]]
            l = "d " + " ".join(kept)
        out.append(l)
    return out


class Run:
    """One scripted launch of the original (ours=False) or our exe, with the state trace read while it runs."""

    def __init__(self, rt, scenario, ours, a):
        self.rt, self.scenario, self.ours, self.a = rt, scenario, ours, a
        saved = dict(os.environ)
        rt.PROBE, rt.EXPECT, rt.FRAMES = "", [], None
        rt.set_headless(not a.real_display)
        self.timeout = rt.scenario_env(scenario)
        self.env = dict(os.environ)
        # Headless runs keep their windows off the screen: a desktop of their own (LR2HOOK_HIDDEN_DESKTOP=0 to see them).
        if not a.real_display:
            self.env["LR2HOOK_HIDDEN_DESKTOP"] = saved.get("LR2HOOK_HIDDEN_DESKTOP", "1")
        self.saves = rt.saves_fixture()  # a saved game to continue from (local-only), or None
        self.args = list(rt.GAME_ARGS)
        self.frames = a.frames or FRAMES.get(scenario) or self.timeout * 30
        import rtstate
        self.rs = rtstate
        import rtobjects
        self.fields = rtstate.race_fields()
        if not getattr(a, "dirty_heap", False):  # the objects hold unwritten members: compared on a zeroed heap only
            self.fields += rtstate.object_fields()
        os.environ.clear()
        os.environ.update(saved)
        spec = rtstate.spec_text(self.fields)
        self.exe = str(EXE) if ours else config()["game"]
        h = hashlib.sha1()
        for f in ("hook/hookmain.cpp", "hook/nulld3d8.cpp", "hook/nulldsound.cpp", "hook/launcher.cpp"):
            h.update((ROOT / f).read_bytes())
        if not a.real_display:
            h.update(rt.D3D_CAPTURE.read_bytes())
            h.update(b"nullsound")  # see start()
        keys = {k: v for k, v in self.env.items() if k.startswith("LR2HOOK_") and k != "LR2HOOK_D3DDATA"}
        h.update(f"{sorted(keys.items())}|{self.args}|{spec}|{a.every}|{a.real_display}".encode())
        h.update(rtobjects.TABLE.read_bytes())
        if getattr(a, "dirty_heap", False):
            h.update(b"dirty heap")
        self.logs = [k for k in LOGS if getattr(a, k, False)]  # draw hashes, sound calls
        if self.logs:
            h.update(" ".join(self.logs).encode())
        if self.saves:
            h.update((self.saves / "GameSave").read_bytes())
        self.key = f"{scenario}-{h.hexdigest()[:12]}"
        self.spec = spec

    def start(self):
        rt = self.rt
        n = hashlib.sha1(f"{self.key}{self.ours}{os.getpid()}{time.time()}".encode()).hexdigest()[:8]
        self.dir = BUILD / "runs" / f"{self.key if self.key.endswith('-calls') else self.scenario}-{'ours' if self.ours else 'orig'}"
        shutil.rmtree(self.dir, ignore_errors=True)
        self.dir.mkdir(parents=True)
        # An empty "My Documents" for this run: nothing the game saves reaches the user's. Short path: 128-byte buffer.
        self.docs = REF / "d" / n
        saved = self.docs / "Games/LEGO Racers 2/Saved Games"
        saved.mkdir(parents=True)
        if self.saves:
            for f in self.saves.iterdir():
                shutil.copy2(f, saved)
        syms = our_symbols() if self.ours else {}
        spec, taps = self.spec, []
        if self.ours:
            spec = "".join(f"{x} {translate(e, syms)} {c}\n" for x, e, c in (l.split() for l in spec.splitlines()))
        for k, (o, s) in TAPS.items():
            if k == "zalloc" and getattr(self.a, "dirty_heap", False):
                continue
            if not (s if self.ours else o):
                continue  # the other exe's
            v = syms.get(s) if self.ours else o
            if v:
                taps.append(f"{k} {v:08x}")
            else:
                die(f"{s} is not in the map: fix TAPS in tools/port.py")
        (self.dir / "trace.spec").write_text(spec)
        if not getattr(self.a, "dirty_heap", False):
            (self.dir / "objects.spec").write_text(object_spec(syms if self.ours else None))
        (self.dir / "taps.txt").write_text("\n".join(taps) + "\n")
        env = dict(self.env, LR2HOOK_LOG=str(self.dir / "tap.log"), LR2TAP_SYMS=str(self.dir / "taps.txt"),
                   LR2HOOK_TRACE=str(self.dir / "trace.spec"), LR2HOOK_TRACEOUT=str(self.dir / "trace.txt"),
                   LR2HOOK_TRACE_EVERY=str(self.a.every),
                   LR2HOOK_OBJECTS=str(self.dir / "objects.spec"), LR2HOOK_STOPFRAME=str(self.frames), LR2HOOK_DOCS=str(self.docs))
        for k in self.logs:
            env[LOGS[k]] = str(self.dir / f"{k}.txt")
        if not self.a.real_display:  # always the silent stand-in for DirectSound, also without --sound: with the
            env[LOGS["sound"]] = str(self.dir / "sound.txt")  # real device some draws vary from run to run (bonus: water)
        if getattr(self.a, "object_frame", None):
            env.update(LR2HOOK_OBJDUMP=str(self.a.object_frame), LR2HOOK_OBJDUMPOUT=str(self.dir / "objects.txt"))
        if getattr(self.a, "trace_frame", None):
            env.update(LR2HOOK_TRACE_DIR=str(self.dir), LR2HOOK_TRACE_FRAMES=str(self.a.trace_frame - 1))
        if getattr(self.a, "shot_times", None):
            env.update(LR2HOOK_SHOT_DIR=str(self.dir), LR2HOOK_SHOTS=self.a.shot_times)
        if LINUX:
            for k in ("LR2HOOK_LOG", "LR2TAP_SYMS", "LR2HOOK_TRACE", "LR2HOOK_TRACEOUT", "LR2HOOK_OBJECTS", "LR2HOOK_DOCS",
                      "LR2HOOK_D3DDATA", "LR2HOOK_OBJDUMPOUT", "LR2HOOK_TRACE_DIR", "LR2HOOK_SHOT_DIR", *LOGS.values()):
                if env.get(k):
                    env[k] = win(env[k])
        env["PATH"] = str(BIN) + os.pathsep + env["PATH"]
        for k, heads in (("LR2HOOK_AUTOSTEER", ("LR2HOOK_STEER_AT", "0x554450;0x554474>0x58;0x554474>0x64>0x140")),
                         ("LR2HOOK_ACTIONS", ("LR2HOOK_ACT_AT", "0x554450;0x55447c>0x58;0x55447c>0x64;0x53e3c0>0xc"))):
            if self.ours and k in env:
                env[heads[0]] = translate(heads[1], syms)
        if self.ours and "LR2HOOK_ACTIONS" in env:
            env["LR2HOOK_ACT_SLOT"] = "0x60"
            env["LR2HOOK_WEAPON_AT"] = (translate("0x554474>0x58;0x53e3c0>0x28;0x5544a4", syms)
                                        + f";{syms['__ZN15cWeaponsManager19RacerDemandsAWeaponEP10cLegoRaceri']:#x}")
        extra = max(getattr(self.a, "extra_time", 0), MOVIE_STALL if self.scenario == "boot" else 0)
        cmd = windows_command([str(BUILD / "lr2launch.exe"), "--timeout", str(60 + self.frames // 10 + extra),
               "--result", win(self.dir / "result.txt"), "--lockwait", str(rt.SLOT_WAIT), "--slots", str(rt.SLOTS),
               "--cwd", win(Path(config()["game"]).parent), "--dll", win(BUILD / "lr2tap.dll"), "--close", "10", win(self.exe),
               *self.args, *((our_args(self.saves) if "/windowed" in self.args else FULL_ARGS) if self.ours else []),
               *(os.environ.get("LR2_OUR_ARGS", "").split() if self.ours else [])])  # ours only (tools/rollback.py)
        self.t0 = time.time()
        self.p = subprocess.Popen(cmd, env=env, stdout=open(self.dir / "launcher.txt", "w"), stderr=subprocess.STDOUT)

    def rows(self):
        """Yield the trace's lines (frame, values) as the game writes them."""
        path, buf, pos = self.dir / "trace.txt", b"", 0
        self.hung, seen, started = False, time.time(), False
        while True:
            done = self.p.poll() is not None
            if not started:  # the launcher may wait long for a game slot: the hang limit starts with the game
                log = self.dir / "launcher.txt"
                started = log.exists() and b"started pid" in log.read_bytes()
                seen = time.time()
            if path.exists():
                with open(path, "rb") as f:
                    f.seek(pos)
                    d = f.read()
                pos += len(d)
                if d:
                    seen = time.time()
                *lines, buf = (buf + d).split(b"\n")
                for l in lines:
                    yield l.decode().split()
            if done:
                return
            if time.time() - seen > (max(STALL, MOVIE_STALL) if self.scenario == "boot" else STALL):
                self.hung = True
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
    logs = {k: REF / f"{run.key}.{k}" for k in run.logs}
    if f.exists() and all(p.exists() for p in logs.values()) and not run.a.fresh:
        rows = [l.split() for l in f.read_text().splitlines()]
        if rows and int(rows[-1][0]) >= run.frames - run.a.every - 1:
            return rows, None
    run.start()
    rows = list(run.rows())
    r = run.finish()
    if r["outcome"] != "ALIVE" or not rows or int(rows[-1][0]) < run.frames - run.a.every - 1:
        return None, f"the ORIGINAL failed: {r['outcome']}, last frame {rows[-1][0] if rows else 'none'} (see {run.dir})"
    REF.mkdir(exist_ok=True)
    for k, p in logs.items():
        if not (run.dir / f"{k}.txt").exists():
            return None, f"the ORIGINAL wrote no {k} log (see {run.dir})"
        shutil.copy2(run.dir / f"{k}.txt", p)
    f.write_text("\n".join(" ".join(x) for x in rows) + "\n")
    return rows, None


def reached(rows):
    """The game modes of a trace, in order: 0 front end, 3 adventure world, 4 race, 6 bonus game."""
    out = []
    for r in rows:
        if r[2] != "?" and (not out or out[-1] != int(r[2], 16)):
            out.append(int(r[2], 16))
    return out


def target_mode(rt, scenario):
    """The game mode a scenario is meant to reach, or None (front end). A run that never gets there proves nothing."""
    for e in rt._PROBES.get(scenario, ("", []))[1]:
        if e.startswith("0x554450="):
            return int(e[9:])
    if scenario == "advcheats":
        return 3
    return 4 if re.search("race|fire|weapons", scenario) else None


def show(h, t, rs):
    v = rs._dec(h, t)
    return f"{v:.9g}" if t == "f" and v is not None else str(v)


def log_lines(kind, path, last):
    """The lines of a draw or sound log up to frame `last`."""
    if not path.exists():
        return []
    out = []
    for l in path.read_text(errors="replace").splitlines():
        if int(l.split(" ", 1)[0]) >= last + (kind == "draws"):  # a frame's sound calls are written at the next one
            break
        out.append(l)
    return out


def readable(line):
    """A sound log line with its floats (8 hex digits after pos / vel / ... ) as numbers."""
    w = line.split()
    if len(w) > 2 and w[1] in ("pos", "vel", "mindist", "maxdist", "listener"):
        w = [f"{struct.unpack('<f', bytes.fromhex(x)[::-1])[0]:.9g}" if re.fullmatch("[0-9a-f]{8}", x) else x for x in w]
    return " ".join(w)


def compare_log(kind, ref, ours, last):
    """-> (passed, report line(s)) for one log, both cut at frame `last`."""
    x, y = log_lines(kind, ref, last), log_lines(kind, ours, last)
    if x == y:
        if kind == "draws":
            draws = sum(int(l.split()[1]) for l in x)
            return bool(draws), f"  draws: {len(x)} frames equal, {draws} draw calls" + ("" if draws else ": NOTHING CHECKED")
        ops = collections.Counter(l.split()[1] for l in x)
        return bool(ops["play"]), (f"  sound: {len(x)} calls equal ({', '.join(f'{n} {k}' for k, n in ops.most_common(6))})"
                                   + ("" if ops["play"] else ": NOTHING PLAYED, nothing checked"))
    i = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
    p, q = (v[i] if i < len(v) else "(log ends)" for v in (x, y))
    frame = (p if i < len(x) else q).split()[0]
    if kind == "draws":
        cols = ("frame", "draws", "vertices", "clear", "state", "transform", "vertex data", "texture")
        which = [c for c, m, n in zip(cols, p.split(), q.split()) if m != n]
        n = sum(a != b for a, b in zip(x, y)) + abs(len(x) - len(y))
        return False, (f"  draws: FAIL first different frame {frame} ({', '.join(which)}), {n} of {len(x)} frames differ;"
                       f" details: port.py draws NAME --frame {frame}")
    before = "".join(f"\n      both      {readable(l)}" for l in x[max(0, i - 3):i])
    return False, (f"  sound: FAIL first different call {i} (frame {frame}), {len(x)} / {len(y)} calls{before}"
                   f"\n      original  {readable(p)}\n      ours      {readable(q)}")


def check(scenario, ref_run, run, a):
    """-> (exit code, report)"""
    out = []
    with concurrent.futures.ThreadPoolExecutor(1) as ex:  # a missing reference is recorded while ours runs
        fut = ex.submit(reference, ref_run)
        cached = (REF / f"{ref_run.key}.txt").exists() and not a.fresh
        ref, err = fut.result()
        if err:
            return 2, f"{scenario}: {err}"
        modes, goal = reached(ref), target_mode(run.rt, scenario)
        if goal is not None and goal not in modes:
            return 2, f"{scenario}: the ORIGINAL never reached game mode {goal} (modes {modes}): this run would check nothing"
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
                if len(row) != len(ref[n]):
                    diffs.setdefault("(number of values)", (int(row[0]), len(ref[n]), len(row), 0))
                if diffs and not a.full:
                    short = True
                    break
            last = int(row[0])
            n += 1
        if not short:
            for _ in rows:
                pass
        r = run.finish(stop=short or run.hung)
    cpu = f", game CPU {r['cpu_ms'] / 1000:.1f} s" if "cpu_ms" in r else ""
    want = min(run.frames, int(ref[-1][0]))
    crash = [e for e in r["exc"] if e.get("unhandled")] or (r["exc"][-1:] if r["outcome"] not in ("ALIVE", "STOPPED") else [])
    ended = not diffs and last < want - a.every and not run.hung
    bad_exit = r.get("close", {}).get("state") not in (None, "CLEAN") and r["outcome"] == "ALIVE"
    ok = not (diffs or crash or ended or bad_exit or run.hung)
    eq = f"{n} samples equal to the original up to frame {last} of {want} (game modes {' '.join(map(str, modes))})"
    if diffs and a.full:
        eq = f"{n} samples compared, first difference in frame {min(d[0] for d in diffs.values())}"
    out.insert(0, f"{scenario}: {'PASS' if ok else 'FAIL'}  {eq}; {run.wall:.1f} s{cpu}"
               + ("" if r["outcome"] in ("ALIVE", "STOPPED") else f"; {r['outcome']}")
               + (f"; exit {r['close']['state']}" if "close" in r else ""))
    for name, (f, x, y, _) in sorted(diffs.items(), key=lambda kv: (kv[1][0], kv[1][3]))[:40]:
        out.append(f"  frame {f}: {name}: original {x}, ours {y}")
    for e in crash[:2]:
        stack = [e["eip"]] + [s - 1 for s in e.get("stack", [])[:14]]
        kind = f" ({'write to' if e['info0'] else 'read of'} {e['info1']:#x})" if e["code"] == 0xC0000005 else ""
        out.append(f"  exception {e['code']:#x}{kind} at:")
        out += [f"    {x:#x}  {s}" for x, s in zip(stack, symbolize(stack))]
    if run.hung:
        out.append(f"  HANG: no new frame for {STALL} s, run stopped")
    if ended and not crash:
        out.append(f"  the run ended early; launcher and tap logs in {run.dir}")
    for k in run.logs:
        passed, text = compare_log(k, REF / f"{ref_run.key}.{k}", run.dir / f"{k}.txt", last)
        ok = ok and passed
        out.insert(1, text)
    if run.logs:
        out[0] = out[0].replace(" PASS ", " PASS " if ok else " FAIL ", 1)
    return 0 if ok else 1, "\n".join(out)


def near(x, y, ulps=0x40):
    """The two dwords are floats that are almost, but not quite, equal."""
    if x == y or (x ^ y) >> 31 or not 0x30000000 < (x & 0x7fffffff) < 0x4f000000:
        return False
    return abs(x - y) < ulps


ANN = re.compile(r"//\s*FUNCTION:\s*LEGORACERS2\s+(0x[0-9a-f]+)")


def our_functions():
    """(source file name, definition line) -> (address, size, name) of the functions in our exe."""
    text = {}
    for l in MAP.read_text(errors="replace").splitlines():
        m = re.match(r"\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8,16})\s", l)
        if m:
            text.setdefault(int(m[2], 16), m[1])
    addrs = sorted(text)
    p = subprocess.run([native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={EXE}", "--output-style=JSON", "--no-inlines"],
                       input="\n".join(map(hex, addrs)), capture_output=True, text=True)
    out = {}
    for i, l in enumerate(p.stdout.splitlines()):
        y = (json.loads(l).get("Symbol") or [{}])[0]
        if y.get("StartLine"):
            f = y.get("StartFileName") or y["FileName"]
            end = addrs[i + 1] if i + 1 < len(addrs) else addrs[i] + 64
            out.setdefault((f.replace("\\", "/").removeprefix(ROOT.as_posix() + "/src/"), y["StartLine"]), (addrs[i], end - addrs[i], y["FunctionName"]))
    return out


def call_pairs():
    """[(original address, our address, name, source position)] of the annotated functions that exist in both exes."""
    funcs = our_functions()
    taken = {o for o, _ in TAPS.values()}
    out = {}
    for f in sorted([*(ROOT / "src").rglob("*.cpp"), *(ROOT / "src").rglob("*.h")]):
        rel = f.relative_to(ROOT / "src").as_posix()
        for i, l in enumerate(f.read_text(errors="replace").splitlines(), 1):
            m = ANN.match(l.strip())
            if m and int(m[1], 16) not in taken:
                hit = next((funcs[(rel, k)] for k in range(i + 1, i + 6) if (rel, k) in funcs), None)
                if hit:
                    out[int(m[1], 16)] = (hit[0], hit[2], f"{rel}:{i + 1}")
    return [(o, *v) for o, v in sorted(out.items())]


SIZES = {"Vector": 3, "Quaternion": 4, "Matrix": 9, "MatDiag": 3, "sPoint": 2, "float": 1, "int": 1, "char": 0, "void": 0,
         "unsigned char": 0, "unsigned short": 0, "short": 0, "unsigned int": 1}


SELF = 256  # dwords of *this in a call record (hook/hookmain.cpp sCallRec); then 6 arguments of 1 + 16, ret, cw
ARGS, RET, REC = 2 + SELF, 2 + SELF + 102, 2 + SELF + 104


def class_sizes():
    """{class: sizeof} from clang's record layouts, computed once per build directory (40 s)."""
    f = BUILD / "sizes.json"
    if not f.exists():
        import port_layout as pl
        db = [e for e in json.loads((BUILD / "compile_commands.json").read_text())
              if re.search(r"/src/(Game Code|Engine)/", e["file"].replace("\\", "/"))]
        out = {}
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as ex:
            for r, _, _ in ex.map(lambda e: pl.dump(e, []), db):
                out.update({re.sub("^(class|struct) ", "", n): size for n, (size, _) in r.items()})
        f.write_text(json.dumps(out))
    return json.loads(f.read_text())


def meaningful(name, outputs=False, sizes={}):
    """The dwords of a call record that this function's signature says exist: not the stack beyond its arguments, nor what
    follows a Vector in memory."""
    depth, params, cur = 0, [], ""
    for ch in re.sub(r"\) const$", ")", name)[name.find("(") + 1:-1]:
        depth += {"(": 1, "<": 1, ")": -1, ">": -1}.get(ch, 0)
        if ch == "," and not depth:
            params.append(cur)
            cur = ""
        else:
            cur += ch
    params += [cur] * bool(cur.strip())
    cls = name.split("(")[0].rsplit("::", 1)
    n = SIZES.get(cls[0], min(sizes[cls[0]] // 4, SELF) if cls[0] in sizes else 64)
    out = set(range(2, 2 + n)) if len(cls) == 2 else set()
    if not outputs and cls[0] in SIZES and not re.match(r"operator[*+-]=|Normalise|Dot|GetLength|Magnitude|TransposedMatMul|AddScaled", cls[-1]):
        out = set()  # only written: what is in it before the call is whatever was there
    if cls[0] == "cMemorySystem" or name.startswith("operator"):
        return set()
    at = ARGS
    for t in params:
        if at >= RET:
            break
        t = t.strip().replace("const", "").strip()
        base = t.rstrip("*& ").strip()
        if t[-1:] in "*&":
            n = SIZES.get(base, 16)
            out |= set(range(at + 1, at + 1 + n))
            at += 17
        else:  # by value: one record slot per dword
            for _ in range(SIZES.get(base, 1) or 1):
                out.add(at)
                at += 17
    return {j for j in out if j < RET}


class Rec:
    """A call record cut down to what its function can use (see `meaningful`): r[0] function, r[1] this, r[RET] return address,
    r[RET + 1] x87 control word (bit 16: `this` is on the stack), r[j] the other dwords of the full REC-dword record that are kept."""
    __slots__ = ("f", "ecx", "ret", "cw", "vals", "ix", "arg1", "out", "eax", "st0", "done")

    def __init__(self, f, ecx, ret, cw, vals, ix, arg1):
        self.f, self.ecx, self.ret, self.cw, self.vals, self.ix, self.arg1 = f, ecx, ret, cw, vals, ix, arg1
        self.out = None  # --io: the same dwords when the call returned, in the order of its return

    def __getitem__(self, j):
        return self.f if j == 0 else self.ecx if j == 1 else self.ret if j == RET else self.cw if j == RET + 1 else self.vals[self.ix[j]]


def read_calls(out, use):
    """Stream the binary call trace (REC dwords per call, a record without function starts a frame) into {frame: [Rec]},
    keeping only the dwords listed in `use` for the function, so memory is a few dozen bytes per call instead of 700."""
    cols = {f: (u, {j: i for i, j in enumerate(u)}) for f, u in use.items()}
    res, cur, open_, order = {}, None, [], 0
    with open(out, "rb") as fh:
        while True:
            d = fh.read(REC * 4 * 2048)
            d = d[:len(d) // (REC * 4) * (REC * 4)]
            if not d:
                return res
            for x in struct.iter_unpack(f"<{REC}I", d):
                if x[0] >> 31:  # a return (--io): of the latest open call of this function
                    for k in range(len(open_) - 1, -1, -1):
                        if open_[k].f == x[0] & 0x7fffffff:
                            r = open_.pop(k)
                            r.out, r.eax, r.st0 = tuple([x[j] for j in cols[r.f][0]]), x[1], x[RET]
                            order += 1
                            r.done = order
                            break
                elif x[0]:
                    u = cols.get(x[0])
                    if u:
                        cur.append(Rec(x[0], x[1], x[RET], x[RET + 1], tuple([x[j] for j in u[0]]), u[1], x[ARGS]))
                        open_.append(cur[-1])
                else:
                    cur = res.setdefault(x[1], [])


def record_calls(rt, a, pairs, frames, use):
    """Run both exes, recording the calls of these frames -> ({frame: original calls}, {frame: our calls})"""
    a.frames = max(frames) + 1
    runs, got = [], []
    for ours in (False, True):
        r = Run(rt, a.scenario, ours, a)
        r.key += "-calls"
        fn = BUILD / "runs" / f"calls-{'ours' if ours else 'orig'}.txt"
        fn.parent.mkdir(parents=True, exist_ok=True)
        fn.write_text("".join(f"{x:x}\n" for x in sorted({p[1] if ours else p[0] for p in pairs})))
        out = fn.with_suffix(".bin")
        out.unlink(missing_ok=True)
        if a.io:
            r.env["LR2HOOK_CALLS_EXIT"] = "1"
        r.env.update(LR2HOOK_CALLS=str(fn), LR2HOOK_CALLSOUT=str(out), LR2HOOK_CALLS_AT=",".join(map(str, frames)))
        r.start()
        runs.append((r, out))
    for r, out in runs:
        for _ in r.rows():
            pass
        res = r.finish()
        cols = {}
        for o, u, *_ in pairs:  # ours: a folded or shared body has several names, the first stands for all
            cols.setdefault(u if r.ours else o, use[o])
        by = read_calls(out, cols) if out.exists() else {}
        out.unlink(missing_ok=True)
        got.append(by)
        if res["outcome"] != "ALIVE":
            die(f"the {'portable' if r.ours else 'original'} run ended with {res['outcome']}: see {r.dir}")
    return got


def by_body(orig, left, his, pair):
    """Pair the calls of one method by the object they run on: the n-th lowest `this` of the original with the n-th lowest of
    ours, then the calls on it in order. Nearly equal bodies cannot be swapped this way. Only when both exes call the same
    number of objects the same number of times (else the heap order says nothing); returns whether it paired."""
    a, b = {}, {}
    for i in left:
        a.setdefault(orig[i].ecx, []).append(i)
    for x in his:
        b.setdefault(x.ecx, []).append(x)
    if len(a) != len(b):
        return False
    ka, kb = sorted(a), sorted(b)
    if any(len(a[p]) != len(b[q]) for p, q in zip(ka, kb)):
        return False
    for p, q in zip(ka, kb):
        pair.update(zip(a[p], b[q]))
    return True


def by_site(orig, left, his, pair, sites):
    """Pair the calls of one function that come from the same caller in both exes, when that caller makes the same number of
    them -> (the original's calls, ours) still unpaired. Calls on stack objects pair in execution order: where a compiler
    puts its temporaries says nothing. Calls on other objects pair by object (`by_body`)."""
    a, b = {}, {}
    for i in left:
        a.setdefault(sites[0](orig[i].ret), []).append(i)
    for x in his:
        b.setdefault(sites[1](x.ret), []).append(x)
    rest, done = [], set()
    for s, mine in a.items():
        q = b.get(s, [])
        if s is None or len(q) != len(mine):
            rest += mine
            continue
        stack = any(orig[i].cw >> 16 for i in mine) or any(x.cw >> 16 for x in q)
        if stack or not by_body(orig, mine, q, pair):
            pair.update(zip(mine, q))
        done.update(map(id, q))
    return sorted(rest), [x for x in his if id(x) not in done]


def caller_sites(all_pairs):
    """(original return address -> caller, our return address -> caller): a caller is the original address of the annotated
    function, None when it is not one (ours: every symbol of the map bounds a function)."""
    theirs = sorted(p[0] for p in all_pairs)
    ours = {u: o for o, u, *_ in reversed(all_pairs)}
    starts = sorted(set(our_symbols().values()) | set(ours))

    def of_theirs(ret):
        k = bisect.bisect(theirs, ret) - 1
        return theirs[k] if k >= 0 else None

    def of_ours(ret):
        k = bisect.bisect(starts, ret - 1) - 1
        return ours.get(starts[k]) if k >= 0 else None

    return of_theirs, of_ours


def pair_calls(orig, ours, by_ours, use, sites):
    """{position of a call of the original: our call} of one frame."""
    def key(r, f, digits):  # the floats among the call's contents, exact or to about three digits
        return tuple([(r[j] + 0x1000 >> 13 if digits else r[j]) if 0x30000000 < (r[j] & 0x7fffffff) < 0x4f000000 else 0
                      for j in use[f]])

    mine, theirs, pair, seen = {}, {}, {}, {}
    for r in ours:
        mine.setdefault(by_ours[r[0]], []).append(r)
    for i, r in enumerate(orig):
        theirs.setdefault(r[0], []).append(i)
    for f, left in theirs.items():
        his = mine.get(f, [])
        total = len(left)
        left, his = by_site(orig, left, his, pair, sites)
        same = len(his) == len(left)
        heap = not any(orig[i].cw >> 16 for i in left)
        if same and len(left) == total and heap and any(j < ARGS for j in use[f]) and by_body(orig, left, his, pair):
            continue  # a method on the same objects in the same order: the objects pair by address, the calls in order
        for digits in (False, True):  # pair equal calls, then the similar ones (one exe may have inlined some)
            if digits and same:
                pair.update(zip(left, his))
                break
            by = {}
            for x in his:
                by.setdefault(key(x, f, digits), collections.deque()).append(x)
            rest = []
            for i in left:
                q = by.get(key(orig[i], f, digits))
                if q:
                    pair[i] = q.popleft()
                else:
                    rest.append(i)
            keep = {id(x) for q in by.values() for x in q}
            left, his = rest, [x for x in his if id(x) in keep]
    return pair


def near_calls(orig, ours, by_ours, use, sites, show=None):
    """Yield (position, original call, our call, its number, differing dwords) for calls with slightly different floats."""
    pair, seen = pair_calls(orig, ours, by_ours, use, sites), {}
    for i, r in enumerate(orig):
        k = seen[r[0]] = seen.get(r[0], -1) + 1
        if i not in pair:
            continue
        o = pair[i]
        # A method of a second base class is entered with the base's address in the original and the object's in ours.
        moved = sum(r[j] != o[j] and 0x38000000 < (r[j] & 0x7fffffff) < 0x48000000 and not near(r[j], o[j], 0x100000)
                    for j in use[r[0]] if j < ARGS) > 2
        if show and i in show:  # any float that differs by less than a factor of about two
            diff = [j for j in use[r[0]] if near(r[j], o[j], 0x800000) and not (moved and j < ARGS)]
            yield i, r, o, k, diff
            continue
        diff = [j for j in use[r[0]] if near(r[j], o[j]) and not (moved and j < ARGS)]
        if diff:
            yield i, r, o, k, diff


def floatlike(x):
    return 0x30000000 < (x & 0x7fffffff) < 0x4f000000


def failed_tests(orig, ours, by_ours, use, sigs, sites):
    """The calls of a frame as function tests: (our order of return, original call, our call, ["where: original, ours"]) for
    each paired call whose float inputs are equal bit for bit and whose outputs (ST0, or what the call wrote) are not.
    Innermost first. `sigs`: {function: the record dwords its signature has}."""
    out = []
    for i, o in pair_calls(orig, ours, by_ours, use, sites).items():
        r = orig[i]
        if r.out is None or o.out is None:
            continue
        sig = sigs[r.f]
        if r.eax == r.arg1 and r.arg1 > 0x10000:  # a struct returned by value: a hidden first argument before the others
            sig = [j if j < ARGS else j + 17 for j in sig if j + 17 < RET] + list(range(ARGS + 1, ARGS + 4))
        sig = [j for j in sig if j in r.ix]
        before = [(r[j], o[j]) for j in sig]
        if any(x != y and (floatlike(x) or floatlike(y)) for x, y in before):
            continue
        bad = []
        for j, (x, y) in zip(sig, before):
            p, q = r.out[r.ix[j]], o.out[o.ix[j]]
            if p != q and (p != x or q != y) and (floatlike(p) or floatlike(q)) and abs(p - q) < 0x800000:
                bad.append((j, p, q))
        if r.st0 != o.st0 and 0xffffffff not in (r.st0, o.st0):
            bad.append((-1, r.st0, o.st0))
        if bad:
            out.append((r.done, r, o, bad))
    return sorted(out, key=lambda t: t[0])


def io_report(rt, a, pairs, lo, hi, keep, every, by_ours, use, sigs, names):
    """calls --io: the function tests of up to --samples frames of (lo, hi]; every function that fails one, once."""
    step = max(1, -(-(hi - lo) // min(a.samples, 64)))  # 64: the harness keeps that many frame numbers
    frames = [f for f in range(hi, max(lo, 1), -step)][::-1]
    t0 = time.time()
    orig, ours = record_calls(rt, a, pairs, frames, keep)
    sites = caller_sites(every)
    found, count = {}, collections.Counter()
    for f in frames:
        for _, r, q, bad in failed_tests(orig[f], ours[f], by_ours, use, sigs, sites):
            count[r.f] += 1
            found.setdefault(r.f, (f, r, q, bad))
    print(f"frames {frames[0]}..{frames[-1]} every {step}: {len(found)} functions fail a test ({time.time() - t0:.0f} s)")

    def what(j):
        if j < ARGS:
            return "return (ST0)" if j < 0 else f"this+{(j - 2) * 4:#x}"
        return f"arg{(j - ARGS) // 17 + 1}" + (f"+{((j - ARGS) % 17 - 1) * 4:#x}" if (j - ARGS) % 17 else "")

    starts = sorted(names)
    for fn, (f, r, q, bad) in list(found.items())[:a.max]:
        k = bisect.bisect(starts, r.ret) - 1
        by = names[starts[k]][0].split("(")[0] if k >= 0 else hex(r.ret)
        print(f"{names[fn][0]}  {fn:#x}  {names[fn][1]}: {count[fn]} times, first in frame {f}, called from {by} (+{r.ret - starts[k]:#x})")
        for j, p, v in bad[:a.values]:
            x, y = (struct.unpack("<f", struct.pack("<I", z))[0] for z in (p, v))
            print(f"    {what(j)}: {x:.9g} ({p:08x}) | {y:.9g} ({v:08x})")
    return 0


def cmd_calls(a):
    rt = harness(a)
    every = call_pairs()
    pairs = [p for p in every if any(t in p[3] for t in a.only.split(","))]
    pairs = [p for p in pairs if meaningful(p[2])]
    names = {o: (n, w) for o, _, n, w in pairs}
    use = {o: sorted(meaningful(n)) for o, _, n, _ in pairs}
    sizes = class_sizes() if a.io else {}
    sigs = {o: sorted(meaningful(n, True, sizes)) for o, _, n, _ in pairs}
    keep = use
    if a.io:  # the outputs too, and the slots as they are behind a hidden return pointer
        keep = {o: sorted({*use[o], *sigs[o], *(j + 17 for j in sigs[o] if ARGS <= j < RET - 17), *range(ARGS + 1, ARGS + 4)})
                for o in use}
    by_ours = {}
    for o, u, *_ in pairs:  # a folded or shared body has several names: the first stands for all
        by_ours.setdefault(u, o)
    sites = None
    t0, lo, hi, step = time.time(), max(0, a.frame - a.back), a.frame, 0
    if a.io:
        return io_report(rt, a, pairs, lo, hi, keep, every, by_ours, use, sigs, names)
    while True:  # each round samples up to 12 frames of (lo, hi] and keeps the interval before the first with a difference
        step = max(1, -(-(hi - lo) // 12))
        frames = [f for f in range(hi, max(lo, 1), -step)][::-1]
        orig, ours = record_calls(rt, a, pairs, frames, keep)
        sites = sites or caller_sites(every)  # needs our map
        bad = next((f for f in frames if next(near_calls(orig[f], ours[f], by_ours, use, sites), None)), None)
        print(f"frames {frames[0]}..{frames[-1]} every {step}: first slightly different floats in {bad} ({time.time() - t0:.0f} s)",
              flush=True)
        if bad is None:
            return 0
        if step == 1:
            break
        lo, hi = max(bad - step, 0), bad
    shown, told, starts = 0, set(), sorted(names)

    def what(j):
        if j < ARGS:
            return f"this+{(j - 2) * 4:#x}"
        return f"arg{(j - ARGS) // 17 + 1}" + (f"+{((j - ARGS) % 17 - 1) * 4:#x}" if (j - ARGS) % 17 else "")

    def flt(x):
        return f"{struct.unpack('<f', struct.pack('<I', x))[0]:.9g}"

    def caller(ret):
        k = bisect.bisect(starts, ret) - 1
        return f"{names[starts[k]][0]} {starts[k]:#x}+{ret - starts[k]:#x}" if k >= 0 else hex(ret)

    show = range(int(a.show.split("-")[0]), int(a.show.split("-")[1]) + 1) if a.show else None
    for i, r, q, k, diff in near_calls(orig[bad], ours[bad], by_ours, use, sites, show):
        if show:
            if i in show:
                print(f"{i} {names[r[0]][0]}: " + "  ".join(f"{what(j)} {flt(r[j])}|{flt(q[j])}" for j in diff[:8]))
            continue
        new = [j for j in diff if (r[j], q[j]) not in told]
        if not new:
            continue  # only repeats values already listed
        told.update((r[j], q[j]) for j in new)
        prev = [names[x[0]][0].split("(")[0] for x in orig[bad][max(0, i - 6):i]]
        print(f"call {i} of frame {bad}: {names[r[0]][0]}  {r[0]:#x}  {names[r[0]][1]}  (its call {k})\n"
              f"    x87 control word {r[RET + 1] & 0xffff:#x} / {q[RET + 1] & 0xffff:#x}; called from {caller(r[RET])}; ours at {symbolize([q[RET] - 1])[0]}\n    calls before it: {', '.join(prev)}")
        for j in new[:6]:
            print(f"    {what(j)}: original {flt(r[j])}, ours {flt(q[j])}")
        shown += 1
        if shown >= a.max:
            break
    return 0


class TraceLine(str):
    """A line of a draw trace that compares without its stack's return addresses (--exact), which differ between the exes."""

    def key(self):
        return self.split(" @")[0]

    def __eq__(self, o):
        return self.key() == o.key()

    def __hash__(self):
        return hash(self.key())


def cmd_draws(a):
    """The draw calls of one frame as text, from both exes, and where they differ."""
    import difflib
    rt = harness(a)
    a.trace_frame, a.frames = a.frame, a.frame + 1
    runs = [Run(rt, a.scenario, ours, a) for ours in (False, True)]
    text = []
    for r in runs:
        r.key += "-draws"
        if a.exact:
            r.env["LR2HOOK_TRACE_EXACT"] = "1"
        r.start()
    for r in runs:
        for _ in r.rows():
            pass
        r.finish()
        f = r.dir / f"trace-f{a.frame - 1:06d}-0.txt"
        if not f.exists():
            die(f"no trace of frame {a.frame} from the {'portable' if r.ours else 'original'} run: see {r.dir}")
        text.append([TraceLine(l) for l in f.read_text(errors="replace").splitlines()[1:]])  # without the time stamp
    diff = list(difflib.unified_diff(*text, "original", "ours", n=3, lineterm=""))
    n = sum(l.startswith("draw ") for l in text[0])
    print(f"frame {a.frame}: {n} draw calls in the original; " + (f"{len(diff)} diff lines" if diff else "traces equal"))
    print("\n".join(l[:240] + (" @" + l.split(" @", 1)[1] if " @" in l[240:] else "") for l in diff[:a.max]))
    return 1 if diff else 0


def cmd_state(a):
    """The object dwords of one frame from both exes (tools/rtobjects.py), and the members that differ."""
    import rtobjects
    rt = harness(a)
    a.object_frame, a.frames = a.frame, a.frame + 1
    runs = [Run(rt, a.scenario, ours, a) for ours in (False, True)]
    got = []
    for r in runs:
        r.key += "-state"
        r.start()
    for r in runs:
        for _ in r.rows():
            pass
        r.finish()
        f = r.dir / "objects.txt"
        if not f.exists():
            die(f"no objects from the {'portable' if r.ours else 'original'} run: see {r.dir}")
        got.append(object_words(f))
    return object_diff(a.frame, *got, a.max, ("original", "ours"))


def object_words(path):
    """A dump of the hook's object words (LR2HOOK_OBJDUMP) -> {(class, instance, offset): value}"""
    words = {}
    for l in path.read_text().splitlines():
        _, c, k, off, v = l.split()
        words[int(c), int(k), int(off, 16)] = int(v, 16)
    return words


def object_diff(frame, x, y, limit, sides):
    """Print the members in which two dumps differ. -> 0 none, 1 some"""
    import rtobjects
    bad = sorted(k for k in x.keys() | y.keys() if x.get(k) != y.get(k))
    classes = [c["name"] for c in rtobjects.load()]
    print(f"frame {frame}: {len(x)} dwords in {sides[0]}, {len(y)} in {sides[1]}, {len(bad)} differ")
    if not bad:
        return 0
    cache = BUILD / "rtnames.json"  # the layouts take 40 s: kept until a header or the table changes
    stamp = max(p.stat().st_mtime for p in [rtobjects.TABLE, *(ROOT / "src").rglob("*.h")])
    want = sorted({classes[c] for c, _, _ in bad})
    names = json.loads(cache.read_text()) if cache.exists() and cache.stat().st_mtime > stamp else {}
    if set(want) - names.keys():
        names.update(json.loads(json.dumps(rtobjects.names(sorted(set(want) - names.keys())))))
        cache.write_text(json.dumps(names))
    groups = {}  # by class and member (array indices left out): one line per member with an example
    for c, k, off in bad:
        members = names[classes[c]].get(str(off), [])
        what = " ".join(m[2] for m in members)
        groups.setdefault((classes[c], re.sub(r"\[\d+\]", "[]", what)), []).append((c, k, off, what, members))
    for (name, _), found in list(groups.items())[:limit]:
        c, k, off, what, members = found[0]
        text = []
        for v in (x.get((c, k, off)), y.get((c, k, off))):
            text.append("-" if v is None else f"{v:08x}"
                        + (f" ({struct.unpack('<f', struct.pack('<I', v))[0]:.9g})" if any(m[0] == "f" for m in members)
                           else ""))
        print(f"  {len(found):5d} x {name}#{k} +{off:#x} {what}: {sides[0]} {text[0]}, {sides[1]} {text[1]}")
    if len(groups) > limit:
        print(f"  {len(groups) - limit} more members")
    return 1


def cmd_shots(a):
    """Screenshots of both exes on the real display at the same game times, and how many pixels differ."""
    import rtvisual
    rt = harness(a)
    a.shot_times = a.at
    a.frames = int(max(float(t) for t in a.at.split(",")) * 30) + 60
    shots = []
    for ours in (False, True):  # one after the other: two windows would fight for the foreground
        r = Run(rt, a.scenario, ours, a)
        r.key += "-shots"
        r.start()
        for _ in r.rows():
            pass
        r.finish()
        shots.append(rtvisual.group_shots(rtvisual.collect_shots(r.dir)))
        print(f"{'ours' if ours else 'original'}: {r.dir}")
    for t in sorted(set(shots[0]) | set(shots[1])):
        if t not in shots[0] or t not in shots[1]:
            print(f"  {t / 1000:g} s: missing from one of the two")
            continue
        x, y = (rtvisual.read_png(s[t][0]) for s in shots)
        print(f"  {t / 1000:g} s: {x.w}x{x.h} / {y.w}x{y.h}, {len(rtvisual.diffset(x, y))} pixels differ")
    return 0 if shots[0] and shots[1] else 2


def compare_bmps(a, b, out):
    """Two dumps of one frame. -> (report, pixels that differ); the differences go to the picture `out`."""
    import rtvisual
    x, y = rtvisual.read_bmp(a), rtvisual.read_bmp(b)
    if (x.w, x.h) != (y.w, y.h):
        return f"sizes differ: {x.w}x{x.h} / {y.w}x{y.h}", x.w * x.h
    n = big = largest = total = 0
    rows = []
    for r, s in zip(x.rows, y.rows):
        row = bytearray(x.w * 3)
        for i in range(0, x.w * 3, 3):
            d = max(abs(r[i] - s[i]), abs(r[i + 1] - s[i + 1]), abs(r[i + 2] - s[i + 2]))
            if d:
                n += 1
                total += d
                big += d > 8
                largest = max(largest, d)
                row[i] = 255 if d > 8 else 0
                row[i + 1] = 255 if d <= 8 else 0
            else:
                row[i] = row[i + 1] = row[i + 2] = r[i + 1] // 4
        rows.append(bytes(row))
    if n:
        rtvisual.write_png(rtvisual.Img(x.w, x.h, rows), out)
    return (f"{n} of {x.w * x.h} pixels differ, {big} by more than 8, largest difference {largest}"
            + (f", mean of the differing {total / n:.1f}" if n else "")), n


def cmd_frames(a):
    """Frame dumps of our exe by frame number with two graphics backends (the real display), and how they differ."""
    global STALL
    a.real_display = True
    rt = harness(a)
    # No state is traced while a movie plays, and `boot` plays all of them (under two minutes) to the end.
    STALL, a.extra_time = MOVIE_STALL, MOVIE_STALL
    at = a.at.split(",")
    numbered = [int(x) for x in at if not x.startswith("m")]
    a.frames = max(numbered) + 2 if numbered else None
    dirs = []
    for backend in (a.base, a.gfx):  # one after the other: two windows would fight for the foreground
        r = Run(rt, a.scenario, True, a)
        r.key += f"-frames"
        out = BUILD / "frames" / f"{a.scenario}-{backend}"
        shutil.rmtree(out, ignore_errors=True)
        out.mkdir(parents=True)
        # Silent: the stand-in for DirectSound, and no device for the movies' sound.
        r.env.update(LR2_GFX=backend, LR2_FRAMEDUMP=a.at, LR2_FRAMEDUMP_DIR=str(out),
                     LR2HOOK_SOUNDLOG=str(out / "sound.txt"), SDL_AUDIO_DRIVER="dummy")
        r.start()
        shutil.rmtree(BUILD / "runs" / f"{a.scenario}-frames-{backend}", ignore_errors=True)
        rows = list(r.rows())
        res = r.finish(stop=r.hung)
        print(f"{backend}: {res['outcome']}, last frame {rows[-1][0] if rows else 'none'}; {out}")
        r.dir.rename(BUILD / "runs" / f"{a.scenario}-frames-{backend}")
        dirs.append(out)
    worst = 0
    for f in at:
        name = f"movie-{int(f[1:]):06d}" if f.startswith("m") else f"frame-{int(f):06d}"
        files = [d / f"{name}.bmp" for d in dirs]
        if not all(x.exists() for x in files):
            print(f"  {name}: missing from {', '.join(d.name for d, x in zip(dirs, files) if not x.exists())}")
            worst = 2
            continue
        text, n = compare_bmps(*files, dirs[1] / f"{name}-diff.png")
        print(f"  {name}: {text}")
        worst = max(worst, 1 if n else 0)
    return worst


def check_sdl(a):
    """The SDL GPU backend, which nothing else in the gate runs: `resolution` (a device reset on the way) on it, on the
    hidden desktop with the real GPU. The game's state must stay the original's, the backend must log no error, and a frame
    before and after the reset must hold a picture. Objects are not compared (dirty_heap): two of them hold the display
    modes, which are this computer's here and the capture's with the original. Whether it is the right picture is `port.py frames`' work."""
    import rtvisual
    out, at = BUILD / "frames" / "gate-sdl", (300, 1150)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    log = out / "gfx.log"
    env = {"LR2_GFX": "sdl", "LR2_GFX_LOG": str(log), "LR2_FRAMEDUMP": ",".join(map(str, at)), "LR2_FRAMEDUMP_DIR": str(out)}
    saved = dict(os.environ)
    os.environ.update(env)
    try:
        worst = cmd_check(argparse.Namespace(**{**vars(a), "scenario": [SDL_SCENARIO], "dirty_heap": True}))
    finally:
        os.environ.clear()
        os.environ.update(saved)
    lines = log.read_text(errors="replace").splitlines() if log.exists() else []
    bad = [l for l in lines if not l.startswith(("driver ", "released after "))]
    seen = []
    for f in at:
        bmp = out / f"frame-{f:06d}.bmp"
        img = rtvisual.read_bmp(bmp) if bmp.exists() else None
        seen.append(len({r[i:i + 3] for r in img.rows for i in range(0, len(r), 3)}) if img else 0)
    ok = bool(lines) and not bad and min(seen) >= 1000
    print(f"  SDL GPU backend: {'ok' if ok else 'FAIL'}, {lines[0] if lines else 'never opened'}, "
          f"colours in frames {' and '.join(map(str, at))}: {' and '.join(map(str, seen))}"
          + "".join(f"\n    {l}" for l in bad[:8]), flush=True)
    return max(worst, 0 if ok else 1)


def check_movie(a):
    """A movie's picture, which the state comparison cannot see: our exe plays `boot` on the SDL GPU backend until it has
    dumped two movie pictures, which must hold one."""
    import rtvisual
    out, at = BUILD / "frames" / "gate-movie", (60, 120)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    r = Run(harness(a), "boot", True, argparse.Namespace(**{**vars(a), "frames": None, "dirty_heap": True}))
    r.env.update(LR2_GFX="sdl", LR2_FRAMEDUMP=",".join(f"m{n}" for n in at), LR2_FRAMEDUMP_DIR=str(out),
                 SDL_AUDIO_DRIVER="dummy")
    r.start()
    files = [out / f"movie-{n:06d}.bmp" for n in at]
    end = time.time() + 90
    while not files[-1].exists() and r.p.poll() is None and time.time() < end:
        time.sleep(0.2)
    time.sleep(0.5)  # the last one is being written
    r.finish(stop=True)
    seen = []
    for f in files:
        img = rtvisual.read_bmp(f) if f.exists() else None
        seen.append(len({row[i:i + 3] for row in img.rows for i in range(0, len(row), 3)}) if img else 0)
    ok = max(seen) >= 100  # a picture may be a fade
    print(f"  movie picture: {'ok' if ok else 'FAIL'}, colours in movie pictures {' and '.join(map(str, at))}: "
          f"{' and '.join(map(str, seen))}", flush=True)
    return 0 if ok else 1


def cmd_gate(a):
    """Both builds must equal the original bit for bit."""
    worst = 0
    if LINUX:
        print("not checked under Wine: full screen (`resolution`: no draw / sound comparison, no device reset on SDL GPU)")
    for x87 in (True, False):
        use_build(x87)
        name, t0 = "x87" if x87 else "SSE2", time.time()
        if build():
            return 1
        print(f"{name} build: ok ({time.time() - t0:.1f} s)", flush=True)
        if x87:  # the platform layer's input, which the harness replaces in the game
            p = subprocess.run(windows_command([str(BUILD / "lr2platformtest.exe")]), capture_output=True, text=True, errors="replace",
                               timeout=60)
            print((p.stdout + p.stderr).strip(), flush=True)
            worst = max(worst, p.returncode if p.returncode in (0, 1, 2) else 1)
        worst = max(worst, cmd_check(a))
        if x87:  # pictures and sound where they are equal in every frame (on SSE2 the gate compares state only)
            worst = max(worst, cmd_check(argparse.Namespace(**{**vars(a), "scenario": list(GATE_PICTURES), "draws": True,
                                                               "sound": True, "dirty_heap": True})))
        else:
            worst = max(worst, check_sdl(a), check_movie(a))
    return worst


def wine_window_frame():
    """Give Wine's windows the frame of FRAME (its own caption is 3 lines taller), in the prefix the games run in. A
    picture of another height is not only another OUR_ARGS: the SSE2 build's camera drifted from the original there."""
    if not os.environ.get("WINEPREFIX"):
        die("set WINEPREFIX to a prefix of the harness's own (it changes the window metrics there)")
    subprocess.run(["wine", "reg", "add", r"HKCU\Control Panel\Desktop\WindowMetrics", "/v", "CaptionHeight", "/d", "-330",
                    "/f"], check=True, capture_output=True)


def harness(a):
    if LINUX:
        wine_window_frame()
    os.environ["LR2_SHARED"] = config()["shared"]
    os.environ["LR2_GAME_EXE"] = config()["game"]
    import rt
    ok, msg = (True, "") if LINUX else rt.disc_state()  # (the game's CD check: rt reads the Windows registry)
    if not ok:
        die(msg)
    if not a.real_display and not rt.D3D_CAPTURE.exists():
        die(f"no {rt.D3D_CAPTURE}: port.py setup --shared DIR, or use --real-display")
    return rt


def cmd_check(a):
    rt = harness(a)
    if getattr(a, "draws", False) and a.real_display:
        die("--draws needs the null Direct3D")
    # Under Wine one at a time: games side by side on one X display ended early (both exes, X "BadWindow" errors).
    with concurrent.futures.ThreadPoolExecutor(1 if LINUX else 4) as ex:  # Run() edits os.environ: build the runs one by one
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
            c.set_defaults(scenario=list(GATE))
        c.add_argument("--frames", type=int)
        c.add_argument("--every", type=int, default=1)
        c.add_argument("--full", action="store_true")
        c.add_argument("--fresh", action="store_true")
        c.add_argument("--real-display", action="store_true")
        c.add_argument("--draws", action="store_true")
        c.add_argument("--sound", action="store_true")
        c.add_argument("--dirty-heap", action="store_true", help="leave the game heap as it is, as a player's run: "
                       "the objects are then not compared")
    c = sp.add_parser("calls")
    c.add_argument("scenario", nargs="?", default="race")
    c.add_argument("--frame", type=int, required=True)
    c.add_argument("--back", type=int, default=240, help="how many frames before it to search (default 240)")
    c.add_argument("--io", action="store_true", help="function tests: record returns too, and list the functions whose "
                   "inputs are equal in both exes and whose outputs differ")
    c.add_argument("--samples", type=int, default=12, help="--io: frames to test, spread over --back (default 12)")
    c.add_argument("--values", type=int, default=3, help="--io: differing values to print per function")
    c.add_argument("--show", help="FIRST-LAST: instead list these calls of the frame with every float that differs moderately")
    c.add_argument("--only", default="", help="only functions whose source path contains one of these (comma separated)")
    c.add_argument("--max", type=int, default=12, help="calls to list (default 12)")
    c.set_defaults(every=1, real_display=False)
    c = sp.add_parser("state")
    c.add_argument("scenario", nargs="?", default="race")
    c.add_argument("--frame", type=int, required=True)
    c.add_argument("--max", type=int, default=60, help="members to print (default 60)")
    c.set_defaults(every=1, real_display=False)
    c = sp.add_parser("draws")
    c.add_argument("scenario", nargs="?", default="race")
    c.add_argument("--frame", type=int, required=True)
    c.add_argument("--max", type=int, default=60, help="diff lines to print (default 60)")
    c.add_argument("--exact", action="store_true", help="transforms and every vertex as hex")
    c.set_defaults(every=1, real_display=False)
    c = sp.add_parser("shots")
    c.add_argument("scenario", nargs="?", default="menu")
    c.add_argument("--at", required=True, help="game times in seconds, comma separated")
    c.set_defaults(every=1, real_display=True, frames=None)
    fr = sp.add_parser("frames")
    fr.add_argument("scenario", nargs="?", default="menu")
    fr.add_argument("--at", required=True, help="frame numbers, comma separated; mN: the Nth movie picture")
    fr.add_argument("--gfx", default="sdl")
    fr.add_argument("--base", default="d3d8")
    fr.set_defaults(every=1, real_display=True, frames=None, fresh=False, draws=False, sound=False)
    s = sp.add_parser("setup")
    s.add_argument("--shared")
    s.add_argument("--game")
    ad = sp.add_parser("addr")
    ad.add_argument("addr", nargs="+")
    a = p.parse_args()
    if a.cmd == "build":
        return build(a.args)
    if X64 and a.cmd not in ("setup", "addr"):
        die("--x64 only builds; tools/port_replay.py runs the 64-bit exe (under a memory limit)")
    return {"gate": cmd_gate, "check": cmd_check, "draws": cmd_draws, "shots": cmd_shots, "frames": cmd_frames, "calls": cmd_calls, "setup": cmd_setup, "state": cmd_state, "addr": cmd_addr}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
