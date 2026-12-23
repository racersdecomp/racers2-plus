#!/usr/bin/env python3
"""The launcher (LINUX.md "The launcher") on the native Linux build, by scripted pad.

  python3 tools/setup_test.py --game DIR [--disc IMAGE] [--keep]

Makes images of a disc from the game folder DIR (with the system's libarchive.so.13, not with our reader's code): plain, raw
sectors, cut off, and packed into InstallShield archives (tools/make_cabinet.py) of versions 5 and 6. Each run has an empty home
folder with one of them in Downloads, picks it, and compares the copied files with DIR; then PLAY must start the game with the
copy. Then the settings and the address of the room service. Only one on this computer is asked (tools/rooms.py): in a script's run the
program itself refuses any other (Net::MayAskRooms).
--disc: also a real disc's image, only read. Needs a display (Xvfb will do) and 6 GB in the temporary folder; about a minute.
"""
import argparse
import concurrent.futures
import ctypes as C
import filecmp
import os
import random
import shutil
import socket
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import make_cabinet
import rooms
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


def run(name, tmp, source, pad, frames, args=("/windowed", "/skipintro"), files=None, **more):
    """One start. source: what lies in Downloads (a link), or None. -> exit code, did the game itself run, the copy, the log"""
    d = tmp / "runs" / name
    for x in ("home/Downloads", "user", "cwd"):
        (d / x).mkdir(parents=True, exist_ok=True)
    if source and source.is_dir():
        shutil.copytree(source, d / "home/Downloads" / source.name, copy_function=os.link)
    elif source and source.stat().st_dev == d.stat().st_dev:
        os.link(source, d / "home/Downloads" / source.name)
    elif source:  # a real disc's image is only read: its folder stands in for Downloads
        (d / "home/Downloads").rmdir()
        (d / "home/Downloads").symlink_to(source.parent)
        (d / "home/.config").mkdir()
        (d / "home/.config/user-dirs.dirs").write_text('XDG_DOWNLOAD_DIR="$HOME/Downloads"\n')
    env = dict(os.environ, HOME=str(d / "home"), LR2_USER_DIR=str(d / "user"), LR2_REPLAY=str(d / "state.txt"), LR2_REPLAY_PADS="deck",
               LR2_REPLAY_PAD=pad, LR2_REPLAY_FRAMES=str(frames), LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy",
               LR2_FRAMEDUMP=str(frames - 5), LR2_FRAMEDUMP_DIR=str(d), **more)
    for f in d.glob("*.bmp"):
        f.unlink()
    env.pop("LR2_ROOMS", None)
    p = subprocess.run([str(EXE), *args], cwd=more.get("CWD", d / "cwd"), env=env, capture_output=True, timeout=120)
    # Its last picture is the game's (frame-) and not the launcher's (setup-).
    return p.returncode, any(d.glob("frame-*.bmp")), d / "user/game", p.stderr.decode(errors="replace")


def settings(tmp, name):
    """plus.cfg as a dictionary, with the language from settings.txt"""
    user = tmp / "runs" / name / "user"
    text = "".join(f.read_text() for f in user.rglob("plus.cfg"))
    text += (user / "settings.txt").read_text().replace("=", " ") if (user / "settings.txt").exists() else ""
    return dict(l.split(" ", 1) for l in text.splitlines())


def presses(keys, at=1.0, gap=0.2):
    return ",".join(f"{at + i * gap:.2f}:{k}:60" for i, k in enumerate(keys))


def typed(text):
    """The pad's way over the keys on the screen, from DONE and back to it"""
    rows, out, y, x = ("1234567890", "abcdefghij", "klmnopqrst", "uvwxyz.-:/"), [], 4, 8
    for c in text:
        ty = next(i for i, r in enumerate(rows) if c in r)
        out += ["UP"] * (y - ty) if ty < y else ["DOWN"] * (ty - y)
        tx = rows[ty].index(c)
        out += ["LEFT"] * (x - tx) if tx < x else ["RIGHT"] * (tx - x)
        out.append("A")
        y, x = ty, tx
    return [*out, "START"]


def archives(tmp, check):
    """The unpacking by itself: all kinds of deflate, both versions, files over several volumes, damage"""
    r = random.Random(1)
    text = bytes(r.choice(b"abcdefgh \n") for _ in range(150000))
    contents = {"a/text.txt": text, "a/noise.bin": r.randbytes(200000), "b/zeros": bytes(300000), "b/short": b"x", "empty": b"",
                "c/d/run.dat": b"ab" * 70000 + text[:777], "last.bin": text[::-1]}
    for version in (5, 6):
        for shape in ({}, {"volume": 60001}, {"volume": 90000, "scramble": True}, {"packed": False, "volume": 77777},
                      {"level": 9, "end": zlib.Z_SYNC_FLUSH}, {"strategy": zlib.Z_FIXED}, {"level": 0, "volume": 50000}):
            for header in (True, False) if not shape else (True,):
                d = Path(tempfile.mkdtemp(dir=tmp))
                (d / "out").mkdir()
                volumes = make_cabinet.write(d, contents, version=version, header=header, **shape)
                p = subprocess.run([str(EXE.parent / "lr2cabinet"), str(d), str(d / "out")], capture_output=True, text=True, timeout=60)
                got = {}
                for line in p.stdout.splitlines()[1:]:
                    i, _, state, folder, name = line.split("\t")
                    got["/".join(filter(None, (folder.replace("\\", "/"), name)))] = (d / "out" / i).read_bytes() if state == "ok" else None
                check(f"archive version {version}, {volumes} volume(s), {shape or 'plain'}{'' if header else ', no .hdr'}",
                      p.returncode == 0 and got == contents)
        d = Path(tempfile.mkdtemp(dir=tmp))
        make_cabinet.write(d, contents, version=6)
        data = bytearray((d / "data1.cab").read_bytes())
        for k in range(100):  # whatever is broken: no crash, and it is noticed
            broken = bytearray(data)
            broken[r.randrange(600, len(data))] ^= 1 << r.randrange(8)
            (d / "data1.cab").write_bytes(broken)
            p = subprocess.run([str(EXE.parent / "lr2cabinet"), str(d)], capture_output=True, text=True, timeout=60)
            if p.returncode != 1 or "BAD" not in p.stdout:
                break
        check(f"archive with a wrong bit: noticed {k + 1} times of 100", k == 99 and p.returncode == 1)
        head = (d / "data1.hdr").read_bytes()
        codes = set()
        for _ in range(200):  # the description itself
            broken = bytearray(head)
            for _ in range(3):
                broken[r.randrange(20, len(head))] = r.randrange(256)
            (d / "data1.hdr").write_bytes(broken)
            codes.add(subprocess.run([str(EXE.parent / "lr2cabinet"), str(d)], capture_output=True, timeout=60).returncode)
        check("archives with a damaged description: no crash", codes <= {0, 1})


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game", type=Path, required=True)
    p.add_argument("--disc", type=Path, help="a real disc's image")
    p.add_argument("--keep", action="store_true", help="leave the temporary folder")
    a = p.parse_args()
    files = game_files(a.game.resolve())
    tmp = Path(tempfile.mkdtemp(prefix="lr2setup"))
    failed = 0

    def check(what, good, log=""):
        nonlocal failed
        failed += not good
        print("ok  " if good else "FAIL", what, "" if good else log[-600:], flush=True)

    def imported(name, source, wanted, second=False, pad="2:A,3:A,4:A,29:A"):
        code, started, copy, log = run(name, tmp, source, pad, 1300)
        got = game_files(copy) if copy.exists() else {}
        check(f"{name}: {len(got)} files copied, equal to the source",
              got.keys() == wanted.keys() and all(filecmp.cmp(got[n], wanted[n], False) for n in wanted), log)
        check(f"{name}: PLAY starts the game (exit {code})", code == 0 and started, log)
        if second:
            code, started, _, log = run(name, tmp, None, "99:A", 300, args=())
            check(f"{name}: the second start asks nothing (exit {code})", code == 0 and started, log)

    def refused(name, source, pad):
        code, started, copy, log = run(name, tmp, source, pad, 300)
        check(f"{name}: nothing is left of it", code == 0 and not started and not copy.exists() and not (copy.parent / "game.new").exists(), log)

    def launcher():
        # The first start in the game's own folder, without a switch: the launcher. PLAY; from then on straight into the game.
        here = dict(CWD=str(a.game.resolve()))
        code, started, _, log = run("here", tmp, None, "99:A", 200, args=(), **here)
        check("in the game's folder: the first start shows the launcher", code == 0 and not started, log)
        code, started, _, log = run("here", tmp, None, presses(["A"]), 400, args=(), **here)
        check("in the game's folder: PLAY starts the game", code == 0 and started, log)
        code, started, _, log = run("here", tmp, None, "99:A", 300, args=(), **here)
        check("in the game's folder: the next start goes straight into it", code == 0 and started, log)
        # The settings: a window, the second size, 30 a second, medium distance, 70 % effects, music off, the next language
        keys = ["DOWN", "A", "RIGHT", "DOWN", "RIGHT", "DOWN", "A", "DOWN", "LEFT", "DOWN", "LEFT", "DOWN", *["LEFT"] * 9, "DOWN", "RIGHT", "B", "UP", "A"]
        code, started, _, log = run("settings", tmp, None, presses(keys), 700, args=("/setup",), **here)
        got = settings(tmp, "settings")
        check(f"settings are kept: {got}", code == 0 and started and got.pop("width", "0") != "0" and got.pop("height", "0") != "0" and
              got == {"windowed": "1", "framelimit": "30", "drawdistance": "1", "sfxvolume": "700", "musicvolume": "0", "launcher": "1",
                      "Language": "4"}, log)

    def online():
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        address = f"ws://127.0.0.1:{port}"
        erase = ["UP"] * 1 + ["X"] * len("wss://rooms.goldenbrick.racing") + ["DOWN"]
        change = ["DOWN", "DOWN", "A", "DOWN", "A", *erase, *typed(address)]  # with a game: PLAY, settings, online
        here = dict(CWD=str(a.game.resolve()))
        service = rooms.start(port)
        try:
            pad = presses([*change, "UP", "A"], gap=0.14)
            seconds = 1 + 0.14 * (len(change) + 2)
            code, _, _, log = run("online", tmp, None, pad, int(seconds * 30) + 400, args=("/setup",), **here)
            check(f"an address typed by pad is kept: {settings(tmp, 'online')}", code == 0 and settings(tmp, "online").get("rooms") == address, log)
            check("the room service answers", f"launcher: {address}: It answers." in log, log)
        finally:
            service.kill()
            service.wait()
        code, _, _, log = run("unasked", tmp, None, presses(["DOWN", "DOWN", "A", "A"]), 200, args=("/setup",), **here)
        check("a script's run does not ask the real one", "wss://rooms.goldenbrick.racing: Not asked" in log and "Asking" not in log, log)
        code, _, _, log = run("online", tmp, None, presses(["DOWN", "DOWN", "A", "A"]), 500, args=("/setup",), **here)
        check("no room service there: it says so", f"launcher: {address}: No room service answers there" in log, log)
        run("online", tmp, None, presses(["DOWN", "DOWN", "A", "DOWN", "DOWN", "A"]), 200, args=("/setup",), **here)
        check("back to the usual address", "rooms" not in settings(tmp, "online"))

    try:
        layout = lambda names: {"install/" + n: f for n, f in names.items()}  # as on the real disc
        plain, raw, cut = tmp / "plain.iso", tmp / "raw.bin", tmp / "cut.iso"
        make_image(plain, layout(files))
        with open(plain, "rb") as s, open(raw, "wb") as o:
            n = 0
            while block := s.read(2048):
                o.write(b"\0" + b"\xff" * 10 + b"\0" + bytes((n // 4500 % 100, n // 75 % 60, n % 75, 1)) + block + bytes(288))
                n += 1
            s.seek(0)
            cut.write_bytes(s.read(plain.stat().st_size // 5))
        # Packed: the small movies and music only, for time; one disc has some of them loose.
        small = {n: f for n, f in files.items() if n.upper() in CORE or f.stat().st_size < 3000000}
        loose = {n: f for n, f in small.items() if n.endswith(".mpg")}
        packed = {}
        for version, header, volume, outside in ((6, True, 40000000, loose), (5, False, 70000000, {})):
            d = tmp / f"packed{version}"
            d.mkdir()
            make_cabinet.write(d, {n: f.read_bytes() for n, f in small.items() if n not in outside}, version=version, header=header, volume=volume, level=1)
            packed[version] = d
        six, five, part = tmp / "packed6.iso", packed[5], tmp / "missing.iso"
        make_image(six, {**{f.name: f for f in packed[6].iterdir()}, **loose})
        make_image(part, {f.name: f for f in packed[6].iterdir() if f.name != "data2.cab"} | {"filler.bin": plain} | loose)
        jobs = [lambda: imported("plain.iso", plain, files, True), lambda: imported("raw.bin", raw, files), lambda: imported("packed6.iso", six, small, True),
                lambda: imported("packed5 (a folder)", five, small), lambda: refused("stopped", plain, "2:A,3:A,4:A,4.5:B"),
                lambda: refused("stopped while unpacking", six, "2:A,3:A,4:A,4.5:B"), lambda: refused("cut.iso", cut, "2:A,3:A,4:A"),
                lambda: refused("missing.iso", part, "2:A,3:A,4:A"), launcher, online, lambda: archives(tmp, check)]
        if a.disc:
            disc = a.disc.resolve()  # an installed game beside it is found first
            pad = "2:A,3:DOWN,3.3:A,4:A,29:A" if (disc.parent / "GAMEDATA.GTC").exists() else "2:A,3:A,4:A,29:A"
            jobs.append(lambda: imported("disc", disc, files, pad=pad))
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            for job in [pool.submit(j) for j in jobs]:
                job.result()
    finally:
        if not a.keep:
            shutil.rmtree(tmp)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
