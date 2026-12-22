#!/usr/bin/env python3
"""The first start's setup screen (LINUX.md "First start") on the native Linux build, by scripted pad.

  python3 tools/setup_test.py --game DIR [--keep]

Makes images of a disc from the game folder DIR (with the system's libarchive.so.13, not with our reader's code): plain, raw
sectors, cut off. Each run has an empty home folder with one of them in Downloads, picks it, and compares the copied files
with DIR; then the program must start by itself with the copy. Needs a display (Xvfb will do) and 2 GB in the temporary folder.
"""
import argparse
import ctypes as C
import filecmp
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "build-linux/LEGORacers2"
CORE = ("COMPRESS.INF", "FILELIST.INF", "GAMEDATA.GTC")


def game_files(game):
    """relative name (lower case) -> file: what a copy must have"""
    out = {}
    for f in sorted(p for p in game.rglob("*") if p.is_file()):
        name = str(f.relative_to(game)).lower()
        media = name.startswith("game data/movies/") and name.endswith(".mpg") or \
            name.startswith("game data/music/") and f.suffix[1:].isdigit()
        if name.upper() in CORE or media:
            out[name] = f
    return out


def make_image(out, files):
    lib = C.CDLL("libarchive.so.13")
    ptr = C.c_void_p
    lib.archive_write_new.restype = lib.archive_entry_new.restype = ptr
    lib.archive_error_string.restype = C.c_char_p
    lib.archive_write_data.argtypes = [ptr, C.c_char_p, C.c_size_t]
    lib.archive_entry_set_size.argtypes = [ptr, C.c_int64]
    a = ptr(lib.archive_write_new())

    def ok(r):
        if r < -20:
            sys.exit(f"libarchive: {lib.archive_error_string(a)}")
    ok(lib.archive_write_set_format_iso9660(a))
    ok(lib.archive_write_add_filter_none(a))
    ok(lib.archive_write_set_options(a, b"joliet,!rockridge,iso-level=2"))
    ok(lib.archive_write_open_filename(a, str(out).encode()))
    for name, source in files.items():
        data = source.read_bytes()
        e = ptr(lib.archive_entry_new())
        lib.archive_entry_set_pathname(e, name.encode())
        lib.archive_entry_set_size(e, len(data))
        lib.archive_entry_set_filetype(e, 0o100000)
        ok(lib.archive_write_header(a, e))
        lib.archive_write_data(a, data, len(data))
        lib.archive_entry_free(e)
    ok(lib.archive_write_close(a))


def run(name, tmp, image, pad, frames, second=False):
    d = tmp / name
    for x in ("home/Downloads", "user", "cwd"):
        (d / x).mkdir(parents=True, exist_ok=True)
    if not second:
        os.link(image, d / "home/Downloads" / image.name)
    env = dict(os.environ, HOME=str(d / "home"), LR2_USER_DIR=str(d / "user"), LR2_REPLAY=str(d / "state.txt"), LR2_REPLAY_PADS="deck",
               LR2_REPLAY_PAD=pad, LR2_REPLAY_FRAMES=str(frames), LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy")
    p = subprocess.run([str(EXE), "/windowed", "/skipintro"], cwd=d / "cwd", env=env, capture_output=True, timeout=120)
    lines = (d / "state.txt").read_text(errors="replace").splitlines()
    # The game data are there (the fourth column) once the game itself runs.
    return p.returncode, any(l.split()[3:4] not in ([], ["-"]) for l in lines if l[:1].isdigit()), d / "user/game"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game", type=Path, required=True)
    p.add_argument("--keep", action="store_true", help="leave the temporary folder")
    a = p.parse_args()
    files = game_files(a.game.resolve())
    tmp = Path(tempfile.mkdtemp(prefix="lr2setup"))
    failed = 0

    def check(what, good):
        nonlocal failed
        failed += not good
        print("ok  " if good else "FAIL", what, flush=True)
    try:
        plain, raw, cut = tmp / "plain.iso", tmp / "raw.bin", tmp / "cut.iso"
        make_image(plain, {("install/" if n.upper() in CORE else "") + n: f for n, f in files.items()})
        with open(plain, "rb") as s, open(raw, "wb") as o:
            n = 0
            while block := s.read(2048):
                o.write(b"\0" + b"\xff" * 10 + b"\0" + bytes((n // 4500 % 100, n // 75 % 60, n % 75, 1)) + block + bytes(288))
                n += 1
            s.seek(0)
            cut.write_bytes(s.read(plain.stat().st_size // 5))
        for image in (plain, raw):
            code, started, copy = run(image.stem, tmp, image, "2:A,3:A", 900)
            got = game_files(copy) if copy.exists() else {}
            check(f"{image.name}: {len(got)} files copied, equal to the source",
                  got.keys() == files.keys() and all(filecmp.cmp(got[n], files[n], False) for n in files))
            check(f"{image.name}: the game started (exit {code})", code == 0 and started)
            code, started, _ = run(image.stem, tmp, image, "99:A", 300, True)
            check(f"{image.name}: the second start asks nothing (exit {code})", code == 0 and started)
        code, started, copy = run("stop", tmp, plain, "2:A,3:A,5:B", 300)
        check("a stopped copy leaves nothing", code == 0 and not started and not copy.exists() and not (copy.parent / "game.new").exists())
        code, started, copy = run("cut", tmp, cut, "2:A,3:A", 300)
        check("a cut off image is refused", code == 0 and not started and not copy.exists())
    finally:
        if not a.keep:
            shutil.rmtree(tmp)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
