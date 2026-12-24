#!/usr/bin/env python3
"""The Windows package (WINDOWS.md): the x64 program for a player's own game files, with the starter that keeps it up to date.

  python3 tools/windows.py package [--site]    build-windows/lr2-plus-windows/ and lr2-plus-windows.zip. --site: for the site, whose installed
                                               copies follow it wherever it goes; without it a copy is only replaced by a later commit's
  python3 tools/windows.py starter OUT         only port/windows/start.cpp, as OUT (tools/update_windows_test.py)

The program is tools/port.py's x64 build, made again in build-windows/: there without the original's icons and dialog, which port.py takes
from your copy of the game and which must not be given out. The toolchain: python3 -I tools/fetch_portable_toolchain.py --online
"""
import argparse
import datetime
import hashlib
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
os.environ["LR2_X64"] = "1"  # tools/port.py's --x64
os.environ["LDFLAGS"] = "-Wl,--no-insert-timestamp"  # the same bytes from the same commit; CMake takes it over
import online
import port
import port_resources

NAME = "lr2-plus-windows"
BUILD = ROOT / "build-windows"
STARTER = "LEGO Racers 2 Plus.exe"
WINDOWS = ROOT / "port/windows"
# All that may be in a package and the most bytes of it. The game's own files must never get in.
CONTENTS = {STARTER: 1e6, "Launcher.cmd": 1e3, "README.txt": 3e4, "program/update.exe": 1e6, "program/LEGORacers2.exe": 9e6, "program/lr2online.dll": 6e6,
            "program/cacert.pem": 4e5, "program/netplay_ranges.txt": 1e5, "program/VERSION": 200, "program/BUILD": 200}
PROGRAMS = [n for n in CONTENTS if n.endswith((".exe", ".dll"))]


def tool(name):
    return port.native(f"llvm-mingw/bin/{name}")


def run(args, what):
    p = subprocess.run([str(a) for a in args], capture_output=True, text=True, errors="replace")
    if p.returncode:
        port.die(f"{what} failed\n{p.stdout[-3000:]}{p.stderr[-3000:]}")
    return p.stdout


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True).stdout.strip()


def commit():
    return git("describe", "--always", "--dirty", "--exclude=*")  # as the site's build says it (goldenbrick.racing, tools/packages.mjs, which compares)


def resource(out, *defines):
    """port/windows/start.rc, compiled. -> True if there was none before"""
    new = not out.exists()
    out.parent.mkdir(parents=True, exist_ok=True)
    made = out.with_name("new.res")
    run([tool("x86_64-w64-mingw32-windres"), f"-I{WINDOWS}", f'-DCOMMIT=\\"{commit()}\\"', *defines, WINDOWS / "start.rc", made], "the resources")
    if new or made.read_bytes() != out.read_bytes():  # an unchanged file does not link again
        shutil.copyfile(made, out)
    made.unlink()
    return new


def starter(out):
    res = out.with_suffix(".res")
    resource(res, "-DMANIFEST")
    run([tool("x86_64-w64-mingw32-clang++"), "-std=gnu++17", "-O2", "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fno-rtti", "-DUNICODE", "-mwindows", "-static",
         f"-I{ROOT}", WINDOWS / "start.cpp", res, "-o", out, "-lwinhttp", "-lbcrypt", "-Wl,-s,--no-insert-timestamp"], "the starter")


def build():
    port.BUILD, port.EXE, port.MAP = BUILD, BUILD / "LEGORacers2.exe", BUILD / "LEGORacers2.map"
    port_resources.write = lambda _, out: resource(Path(out) / "lr2.res")  # ours, not the original's
    if port.build():
        port.die("the x64 build failed")


def check_contents(out):
    """Stops when something else, or something larger, is in the package than belongs there."""
    names = {f.relative_to(out).as_posix(): f for f in out.rglob("*") if not f.is_dir()}
    for name, f in names.items():
        most = CONTENTS.get(name) or (6e4 if re.fullmatch(r"program/licenses/[\w.-]+\.(txt|md)", name) else -1)
        if f.stat().st_size > most:
            port.die(f"{name} ({f.stat().st_size} bytes) does not belong into the package: windows.py CONTENTS")
        data = f.read_bytes()
        if name in PROGRAMS:
            if data[:2] != b"MZ":
                port.die(f"{name} is no program")
            if str(Path.home()).encode() in data:
                port.die(f"{name} says where it was made")
        elif b"\0" in data:
            port.die(f"{name} is no text")
    missing = [n for n in CONTENTS if n not in names]
    if missing:
        port.die(f"not in the package: {', '.join(missing)}")


def package(site=False):
    if not online.available():
        port.die("the package needs online play: python3 -I tools/fetch_portable_toolchain.py --online")
    build()
    out = BUILD / NAME
    program = out / "program"
    shutil.rmtree(out, ignore_errors=True)
    (program / "licenses").mkdir(parents=True)
    for name in ("LEGORacers2.exe", "lr2online.dll"):
        run([tool("llvm-strip"), "-o", program / name, BUILD / name], "strip")
    starter(BUILD / "start.exe")
    shutil.copyfile(BUILD / "start.exe", out / STARTER)
    shutil.copyfile(BUILD / "start.exe", program / "update.exe")
    for name in ("cacert.pem", "netplay_ranges.txt"):  # stripping moves nothing
        shutil.copyfile(BUILD / name, program / name)

    def text(source, target):  # with the line ends of old editors
        target.write_bytes(source.read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
    text(WINDOWS / "README.txt", out / "README.txt")
    text(WINDOWS / "package.cmd", out / "Launcher.cmd")
    (program / "VERSION").write_text(f"LEGO Racers 2 Plus for Windows x64, {commit()}\n")
    third = ROOT / "third_party"
    for name, source in (("LGPL-3.0.txt", ROOT / "LICENSE"), ("GPL-3.0.txt", ROOT / "COPYING"),
                         ("SDL3.txt", port.TOOLS / port.tc.SDL / "LICENSE.txt"), ("core-math.txt", third / "core-math/LICENSE"),
                         ("ogg.txt", third / "xiph/ogg/COPYING"), ("vorbis.txt", third / "xiph/vorbis/COPYING"),
                         ("pl_mpeg.txt", third / "pl_mpeg/LICENSE")):
        shutil.copyfile(source, program / "licenses" / name)
    online.add_licenses(program / "licenses")
    # What the updates know it by: a hash of all the rest, the commit's time, and whom it follows.
    files = sorted(f for f in out.rglob("*") if f.is_file())
    build_id = hashlib.sha256("".join(f"{f.relative_to(out).as_posix()} {hashlib.sha256(f.read_bytes()).hexdigest()}\n" for f in files).encode()).hexdigest()[:16]
    time = int(git("log", "-1", "--format=%ct") or 0)
    (program / "BUILD").write_text(f"{build_id} {time} {'site' if site else 'own'}\n")
    check_contents(out)
    archive = BUILD / f"{NAME}.zip"
    when = datetime.datetime.fromtimestamp(time, datetime.timezone.utc).timetuple()[:6]
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(f for f in out.rglob("*") if f.is_file()):
            info = zipfile.ZipInfo(f"{NAME}/{f.relative_to(out).as_posix()}", when)
            info.compress_type, info.create_system = zipfile.ZIP_DEFLATED, 0
            z.writestr(info, f.read_bytes(), compresslevel=9)
    print(f"{out}\n{archive} ({archive.stat().st_size / 1e6:.1f} MB), version {build_id}, netplay {(program / 'netplay_ranges.txt').read_text().split()[1]}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=["package", "starter"])
    p.add_argument("out", nargs="?", type=Path)
    p.add_argument("--site", action="store_true")
    a = p.parse_args()
    return starter(a.out or p.error("where to?")) if a.command == "starter" else package(a.site)


if __name__ == "__main__":
    sys.exit(main())
