"""What tools/port.py and tools/linux.py make for netplay (port/netplay.cpp), beside the program they build:

  netplay_build.h     before compiling: NETPLAY_BUILD, a hash of the sources. Two players need the same one; the program
                      files cannot be compared, a Windows and a Linux one always differ.
  netplay_ranges.txt  after linking, from lld's map: where the .data and .bss of the units under src/ are (not the platform
                      layer, netplay, SDL or the C runtime): what netplay rolls back besides the heap."""
import hashlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MARK = "g_netplayMark"
# What the simulation is compiled from, or how. Not port/web, port/linux, gfx/ or the tools: they differ by system anyway.
SOURCES = ["src", "third_party/core-math", "port/include", "cmake/lr2_sources.cmake", "port/CMakeLists.txt", "port/roundeven.c",
           "port/netplay.cpp", "port/netplay_room.cpp", "port/netplay_room.h", "port/netplay_history.cpp", "port/netplay_history.h", "port/netplay_screen.cpp", "port/netplay_screen.h", "port/netplay_transport.h", "port/netplay_socket.cpp", "port/netplay_rtc.cpp", "port/online/online.h", "port/lobby.cpp", "port/lobby.h", "port/player_name.h", "port/profile.h", "port/rating.h",
           "port/input.cpp", "port/input.h", "port/sub_frame.cpp", "port/limits.cpp", "port/port_stubs.cpp", "port/static_order.cpp"]
SUFFIXES = {".cpp", ".c", ".h", ".inc", ".cmake", ".txt"}


def source_hash():
    h = hashlib.sha256()
    for top in SOURCES:
        path = ROOT / top
        files = sorted((p for p in path.rglob("*") if p.suffix.lower() in SUFFIXES),
                       key=lambda p: p.relative_to(ROOT).as_posix()) if path.is_dir() else [path]
        for p in files:
            h.update(p.relative_to(ROOT).as_posix().encode() + b"\0")
            h.update(p.read_bytes().replace(b"\r\n", b"\n") + b"\0")  # git may have changed the line ends
    return h.hexdigest()[:8]


def replace(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def write_header(build):
    build.mkdir(parents=True, exist_ok=True)
    replace(build / "netplay_build.h", f"#define NETPLAY_BUILD 0x{source_hash()}u\n")


def ranges_from_map(text):
    """-> [(offset from where the program is loaded, size, unit)], the mark's offset. Any of lld's map formats."""
    root = (ROOT / "src").as_posix().split(":", 1)[-1].lower()  # the object's path holds the source's
    out, mark = [], None
    wasm = re.match(r"\s*Addr\s+Off\s+Size\s", text)  # address, place in the file, size; no alignment
    for line in text.splitlines():
        m = re.match(r"\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+(\S.*)$" if wasm else
                     r"\s*([0-9a-f]+)\s+([0-9a-f]+)\s+(?:([0-9a-f]+)\s+)?\d+\s+(\S.*)$", line)
        if not m:
            continue
        at, what = int(m[1], 16), m[4]
        size = int(m[3] or m[2], 16)  # ELF: address, load address, size; Windows: address, size
        if what.strip().lstrip("_") == MARK:
            mark = at
        s = re.match(r"(.*):\((\.data|\.bss)([^)]*)\)$", what)
        if s and size and root in s[1].lower() and not s[3].startswith(".rel.ro"):
            out.append((at, size, s[1][s[1].lower().find(root) + len(root) + 1:].removesuffix(".o").removesuffix(".obj")))
    return out, mark


def write_ranges(build, mapfile, name="netplay_ranges.txt"):
    """0, or what is wrong."""
    out, mark = ranges_from_map(mapfile.read_text(errors="replace"))
    if not out or mark is None:
        return f"no ranges or no {MARK} in {mapfile}"
    header = re.search(r"0x([0-9a-f]+)", (build / "netplay_build.h").read_text())[1]
    replace(build / name, f"build {header} {mark:x}\n" + "".join(f"{a:x} {n:x} {u}\n" for a, n, u in out))
    return 0
