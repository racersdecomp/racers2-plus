"""What no comparison with the original shows: reads and writes outside a block or an array, use after free, and what x86,
ARM and WebAssembly answer differently (a float too large for its integer, a shift by the width or more). The 64-bit
build with clang's address and undefined behaviour sanitizers and the game's own heap replaced by malloc, run through
replay scenarios (tools/port_replay.py) on the SDL GPU backend. The replays skip movies and save nothing: `platform`
runs the platform layer's test (files, saving) and decodes every movie under the same sanitizers.

  python tools/port_asan.py [SCENARIO ...] [--frames N] [--keep-going]     default: platform, menu, race, adventure

Builds build-port-asan/ first. --keep-going reports every place once instead of stopping at the first. Memory the game
reads before writing it is zero here, as in a fresh heap. Exit 0 clean, 1 reports, 2 could not run."""
import argparse
import os
import re
import shutil
import subprocess
import sys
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


def build(keep_going):
    port.BUILD = BUILD
    if not (BUILD / "build.ninja").exists():
        lib = port.sdl()
        p = port.cmake(port.ROOT / "port", BUILD, "-DLR2_ASAN=ON", f"-DSDL3_LIB={lib.as_posix()}",
                       ) if lib else None
        if not lib or p:
            print(p.stdout[-1500:] + p.stderr[-3000:] if p else "no SDL3")
            return 1
    if port.build(["LEGORacers2.exe", "lr2platformtest.exe"]):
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
    for args in ([], ["--movie", "|".join(str(m) for m in movies)]):
        p = memcap.run([str(BUILD / "lr2platformtest.exe"), *args], timeout=600, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                       errors="replace", env=dict(os.environ, SDL_AUDIO_DRIVER="dummy"))
        print("".join(f"  {l}\n" for l in p.stdout.splitlines()), end="")
        if p.returncode or p.timed_out:
            print(f"  platform test: exit {p.returncode}, {p.stderr[-2000:]}")
            ok = False
    return ok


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
    logs = BUILD / "asan"
    os.environ["PATH"] = str(port.TOOLS / "llvm-mingw/bin") + os.pathsep + os.environ["PATH"]  # llvm-symbolizer
    worst = 0
    for name in a.scenario or ["platform", "menu", "race", "adventure"]:
        shutil.rmtree(logs, ignore_errors=True)
        logs.mkdir()
        # Zero-filled blocks: the game reads some memory it never wrote, and its own heap starts as zeros.
        os.environ["ASAN_OPTIONS"] = (f"log_path='{(logs / 'log').as_posix()}':max_malloc_fill_size=1000000000:"
                                      "malloc_fill_byte=0:quarantine_size_mb=64:detect_odr_violation=0:alloc_dealloc_mismatch=0:"
                                      f"halt_on_error={int(not a.keep_going)}")
        print(f"{name}:")
        if name == "platform":
            ok = platform()
        else:
            rows, ok = port_replay.run("asan", name, rt.SCENARIOS[name][1],
                                       a.frames or port_replay.FRAMES.get(name) or rt.SCENARIOS[name][2] * 30, "",
                                       rt._SCENARIO_ENV.get(name, {}))
        text = "".join(f.read_text(errors="replace") for f in sorted(logs.iterdir()))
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
