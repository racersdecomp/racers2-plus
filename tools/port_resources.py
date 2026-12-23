"""PORT: the original exe's resources (icons, the /options dialog) for our exe, from your own copy of the game.

`port.py build <disc image | disc drive or folder | exe>` copies the retail exe to iso/install/ (ignored by git), as
the preservation repository's tools/build.py does; every later build copies its resources into the build directory.
Nothing of them is in this repository. Standard library only; an image needs 7-Zip."""
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAME = "LEGO Racers 2.exe"
RETAIL = ROOT / "iso" / "install" / NAME
SHA256 = "074899f5e94ecae323f4928b9bfed6d67d7c9414cd625ff506fe3bf4a748f168"


def is_source(arg):
    """Is this `port.py build` argument a copy of the game, and not something for ninja?"""
    path = arg + "\\" if len(arg) == 2 and arg[1] == ":" else arg
    if arg.lower().endswith(".iso"):
        return True  # a mistyped path gets a message about it, not ninja's
    return (os.path.isdir(path) and os.path.isfile(os.path.join(path, "install", NAME))) or (
        arg.lower().endswith(NAME.lower()) and os.path.isfile(arg))


def find_7z():
    for n in ('7z', '7za', '7zz', '7zr'):
        p = shutil.which(n)
        if p:
            return p
    for p in (r'C:\Program Files\7-Zip\7z.exe', r'C:\Program Files (x86)\7-Zip\7z.exe'):
        if os.path.exists(p):
            return p
    sys.exit('7-Zip not found (install it or put 7z on PATH)')


def extract(source):
    """The retail exe of `source` -> RETAIL. Exits with a message if there is none."""
    if len(source) == 2 and source[1] == ":":
        source += "\\"  # "D:" alone means the current directory of drive D
    if not os.path.exists(source):
        raise SystemExit(f"no such file or drive: {source}")
    with tempfile.TemporaryDirectory(prefix="lr2_disc_") as tmp:
        if os.path.isdir(source):
            found = os.path.join(source, "install", NAME)
        elif source.lower().endswith(".exe"):
            found = source
        else:
            r = subprocess.run([find_7z(), "e", "-y", "-o" + tmp, os.path.abspath(source),
                                os.path.join("install", NAME)],
                               stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            found = os.path.join(tmp, NAME)
            if r.returncode or not os.path.isfile(found):
                raise SystemExit(f"7-Zip found no install\\{NAME} in {source} (is it an image of the game disc?)")
        if not os.path.isfile(found):
            raise SystemExit(f"no install\\{NAME} in {source} (is it the game disc?)")
        if hashlib.sha256(Path(found).read_bytes()).hexdigest() != SHA256:
            raise SystemExit(f"{found} is not the retail exe (another release, patched or damaged)")
        RETAIL.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(found, f"{RETAIL}.part")  # no half-written file after an interrupted run
        os.replace(f"{RETAIL}.part", RETAIL)
    print(f"copied the original exe to {RETAIL}")


def resources(data):
    """(type, id, language, bytes) of a PE32 file's resources; all of this exe's are numbered."""
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    sections, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    rva = struct.unpack_from("<I", data, pe + 24 + 96 + 2 * 8)[0]  # the third data directory
    spans = [struct.unpack_from("<IIII", data, pe + 24 + optional + i * 40 + 8) for i in range(sections)]

    def offset(address):
        for virtual_size, start, raw_size, raw in spans:
            if start <= address < start + max(virtual_size, raw_size):
                return address - start + raw
        raise ValueError("a resource address outside the sections")

    root = offset(rva)

    def entries(at):
        named, numbered = struct.unpack_from("<HH", data, root + at + 12)
        for i in range(named + numbered):
            name, child = struct.unpack_from("<II", data, root + at + 16 + i * 8)
            if name & 0x80000000:
                raise ValueError("a named resource")
            yield name, child & 0x7fffffff

    for kind, names in entries(0):
        for name, languages in entries(names):
            for language, leaf in entries(languages):
                address, size = struct.unpack_from("<II", data, root + leaf)
                yield kind, name, language, data[offset(address):offset(address) + size]


def res_file(data):
    """Those resources as a Win32 .res file, which the linker takes."""
    def entry(kind, name, language, body):
        header = struct.pack("<HHHHIHHII", 0xffff, kind, 0xffff, name, 0, 0x1030, language, 0, 0)
        return struct.pack("<II", len(body), 8 + len(header)) + header + body + b"\0" * (-len(body) % 4)

    return entry(0, 0, 0, b"") + b"".join(entry(*r) for r in resources(data))  # the empty first entry: 32-bit


def write(fallback_exe, out):
    """lr2.res in `out`, from the extracted retail exe, else from `fallback_exe` (the harness's original).
    -> True if there was none before (CMake has to be configured again to see it)."""
    exe = RETAIL if RETAIL.exists() else Path(fallback_exe)
    res = Path(out) / "lr2.res"
    try:
        content = res_file(exe.read_bytes())
    except (OSError, ValueError, struct.error) as e:
        print(f"building without the original's icon and dialog ({exe}: {e}); "
              "give your disc to get them: python tools/port.py build <disc image | drive | exe>")
        return False
    new = not res.exists()
    if new or res.read_bytes() != content:  # an unchanged file does not link again
        res.parent.mkdir(parents=True, exist_ok=True)
        res.write_bytes(content)
    return new
