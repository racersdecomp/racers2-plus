"""What no comparison with the original shows: reads and writes outside a block or an array, use after free, and what x86,
ARM and WebAssembly answer differently (a float too large for its integer, a shift by the width or more). The 64-bit
build with clang's address and undefined behaviour sanitizers and the game's own heap replaced by malloc, run through
replay scenarios (tools/port_replay.py) on the SDL GPU backend. Besides tools/rt.py's scenarios:

  platform   the platform layer's test (files, saving), and every movie decoded with the mixer beside it
  movies     the start-up movies played by the game's own code (a replay otherwise skips movies)
  saveload   main menu, LOAD / SAVE: saves the game (GameSave, LR2.cfg), then a second run of the same user folder reads
             both back

On Linux it needs a 64-bit Wine (Debian: wine64) and a 64-bit WINEPREFIX; without one it only builds. (The 32-bit
sanitizer does not start under Wine 10.0: its fixed shadow range is already reserved.) There `race`, `adventure` and
`demo` end part way in a stack overflow with no report (PORT_QUEUE.md 60).
  python tools/port_asan.py [SCENARIO ...] [--frames N] [--keep-going]     default: all of platform, movies, saveload,
                                                                           menu, race, adventure

Builds build-port-asan/ first. --keep-going reports every place once instead of stopping at the first. Memory the game
reads before writing it is zero here, as in a fresh heap. Exit 0 clean, 1 reports, 2 could not run."""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

os.environ["LR2_X64"] = "1"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import memcap
import port
import port_replay

BUILD = port.ROOT / "build-port-asan"
# Indices outside an array that stay inside the object and read what the original reads there.
KNOWN = {
    "D3D Render States.cpp: index -1 out of bounds for type 'int[800]'": "texture -1 is m_WhiteTexture, the member before",
    "D3D Render Terrain.cpp: index -1 out of bounds for type 'sMapGrid[4]'": "the tile that ends the list: its count is not used",
    "D3D Renderer Setup.cpp: index 32 out of bounds for type 'DWORD[32]'": "[stage][state] indexed as one row",
    "D3D Renderer Setup.h: index N out of bounds for type 'DWORD[32]'": "[stage][state] indexed as one row",
    "Flame Trail.cpp: index -1 out of bounds for type 'sRageFlamePoint[16]'": "an address, used only with two points or more",
}
RUNTIME = "libclang_rt.asan_dynamic-x86_64.dll"
# Main menu (the third entry is LOAD / SAVE), then SAVE or LOAD and YES.
SAVE_KEYS = "6:DOWN/D,6.6:DOWN/D,7.2:DOWN/D,7.8:DOWN/D,9:ENTER/D,12:DOWN/D,14:ENTER/D,17:LEFT/D,18:ENTER/D,23:ENTER/D"
LOAD_KEYS = "6:DOWN/D,6.6:DOWN/D,7.2:DOWN/D,7.8:DOWN/D,9:ENTER/D,12:ENTER/D,15:LEFT/D,16:ENTER/D,21:ENTER/D"


def build(keep_going):
    port.BUILD = BUILD
    port.DEFS = ["-DLR2_ASAN=ON"]  # build() configures, also again when it has to
    if port.build(["LEGORacers2.exe", "lr2platformtest.exe"]):
        return 1
    for exe in ("LEGORacers2.exe", "lr2platformtest.exe"):  # without it every run is "clean"
        if RUNTIME.encode() not in (BUILD / exe).read_bytes():
            print(f"{exe} was built without the address sanitizer: delete {BUILD}")
            return 1
    for d in ("x86_64-w64-mingw32/bin", "bin"):
        if (port.TOOLS / "llvm-mingw" / d / RUNTIME).exists():
            for f in [RUNTIME, "libc++.dll", "libunwind.dll"]:
                if (port.TOOLS / "llvm-mingw" / d / f).exists():
                    shutil.copy2(port.TOOLS / "llvm-mingw" / d / f, BUILD)
            return 0
    print(f"no {RUNTIME} in the toolchain")
    return 1


def platform():
    """The platform layer's test, then every movie of the game decoded to its end with the mixer beside it."""
    movies = sorted((Path(port.config()["game"]).parent / "game data" / "Movies").glob("*.mpg"))
    ok = bool(movies)
    for args in ([], ["--movie", "|".join(port.win(m) for m in movies)]):
        p = memcap.run(port.windows_command([str(BUILD / "lr2platformtest.exe"), *args]), timeout=600, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                       errors="replace", env=dict(os.environ, SDL_AUDIO_DRIVER="dummy"))
        print("".join(f"  {l}\n" for l in p.stdout.splitlines()), end="")
        if p.returncode or p.timed_out:
            print(f"  platform test: exit {p.returncode}, {p.stderr[-2000:]}")
            ok = False
    return ok


def symbolized(report):
    """Frames of a report as "function file:line" (Wine: the runtime has no symbolizer, so it names module+offset)."""
    exe = BUILD / "LEGORacers2.exe"

    def name(m):
        # Wine's runtime prints the whole address after "exe+", not the offset into the module
        relative = [] if int(m[2], 16) >= 0x140000000 else ["--relative-address"]
        p = subprocess.run([port.native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={exe}", *relative,
                            "--demangle", "--basenames", "--no-inlines", m[2]], capture_output=True, text=True)
        return f"{m[1]} in " + " ".join(p.stdout.split("\n")[:2])
    return re.sub(r"(?m)^(\s*#\d+ 0x\w+)\s+\(.*LEGORacers2\.exe\+(0x\w+)\).*$", name, report)


def saveload(rt, frames):
    """Save, then load in the same user folder; both files must be there."""
    user = Path(tempfile.mkdtemp(prefix="lr2r"))
    try:
        ok = True
        for tag, keys in (("-save", SAVE_KEYS), ("-load", LOAD_KEYS)):
            ok = port_replay.run("asan", "saveload", keys, frames or 900, tag, {}, user=user)[1] and ok
            saved = sorted(p.name for p in user.rglob("*") if p.is_file())
            if "GameSave" not in saved or "LR2.cfg" not in saved:
                print(f"    not saved: the user folder holds {saved}")
                return False
        return ok
    finally:
        shutil.rmtree(user, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenario", nargs="*")
    ap.add_argument("--frames", type=int)
    ap.add_argument("--keep-going", action="store_true")
    a = ap.parse_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    if build(a.keep_going):
        return 2
    port_replay.BUILDS["asan"] = BUILD
    if port.LINUX and not (shutil.which("wine64") or Path("/usr/lib/wine/wine64").exists()):
        print(f"built {BUILD}; running it needs a 64-bit Wine (Debian: the package wine64)")
        return 2
    logs = BUILD / "asan"
    if port.LINUX:  # the cap counts resident memory there, and the sanitizer's own is large under Wine (4.4 GB seen)
        memcap.LIMIT_MB = 10240
    if not port.LINUX:
        os.environ["PATH"] = str(port.TOOLS / "llvm-mingw/bin") + os.pathsep + os.environ["PATH"]  # llvm-symbolizer
    worst = 0
    for name in a.scenario or ["platform", "movies", "saveload", "menu", "race", "adventure"]:
        shutil.rmtree(logs, ignore_errors=True)
        logs.mkdir()
        # Zero-filled blocks: the game reads some memory it never wrote, and its own heap starts as zeros.
        os.environ["ASAN_OPTIONS"] = (f"log_path='{port.win(logs / 'log') if port.LINUX else (logs / 'log').as_posix()}':max_malloc_fill_size=1000000000:"
                                      "malloc_fill_byte=0:quarantine_size_mb=64:detect_odr_violation=0:alloc_dealloc_mismatch=0:"
                                      f"halt_on_error={int(not a.keep_going)}" + (":symbolize=0" if port.LINUX else ""))
        print(f"{name}:")
        if name == "platform":
            ok = platform()
        elif name == "movies":
            ok = port_replay.run("asan", name, "", a.frames or 750, "", {"LR2_REPLAY_MOVIES": "1"})[1]
        elif name == "saveload":
            ok = saveload(rt, a.frames)
        else:
            rows, ok = port_replay.run("asan", name, rt.SCENARIOS[name][1],
                                       a.frames or port_replay.FRAMES.get(name) or rt.SCENARIOS[name][2] * 30, "",
                                       rt._SCENARIO_ENV.get(name, {}))
        text = "".join(f.read_text(errors="replace") for f in sorted(logs.iterdir()))
        if port.LINUX:
            text = symbolized(text.replace("\r\n", "\n"))
        seen, known = set(), set()
        for report in re.split(r"(?m)^=+$", text):
            what = re.search(r"ERROR: AddressSanitizer:? (.*)", report)
            frames = re.findall(r"#\d+ 0x\w+ in (.*)", report)
            where = tuple(frames[:3])
            if what and where not in seen:
                seen.add(where)
                print(f"    {what[1][:150]}")
                for f in frames[:9]:
                    print(f"        {f[:170]}")
        for line in sorted(set(re.findall(r"(?m)^(.*: runtime error: .*)$", text))):
            place = re.match(r"(.*?:\d+):\d+: runtime error: (.*)", line)
            key = place[1] if place else line
            what = re.sub(r" \(aka .*", "", place[2]) if place else ""
            name = f"{key.rsplit(':', 1)[0].replace(chr(92), '/').rsplit('/', 1)[-1]}: "
            if name + what in KNOWN or name + re.sub(r"index \d+", "index N", what) in KNOWN:
                known.add(key)
            elif key not in seen:
                seen.add(key)
                print(f"    {Path(key).as_posix().replace(port.ROOT.as_posix() + '/', '')}: {place[2][:110] if place else ''}")
        worst = max(worst, 0 if ok and not seen else 1)
        print(f"  {len(seen)} places" + (f", {len(known)} known" if known else ""))
    return worst


if __name__ == "__main__":
    sys.exit(main())
