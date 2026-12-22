"""PLUS: the original exe's icon, for ours. Read from the installed game at build time; nothing of it is in the repository.

write(exe, out) puts lr2.ico and lr2.rc into `out`. -> True if lr2.rc was not there before."""
import struct
from pathlib import Path

ICON, GROUP_ICON = 3, 14


def resources(data):
    """{type: {id: bytes}} of a PE file's numbered resources (the first language of each)."""
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    sections, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    table = pe + 24 + optional
    rva = struct.unpack_from("<I", data, pe + 24 + 96 + 2 * 8)[0]  # PE32's third data directory
    spans = [struct.unpack_from("<IIII", data, table + i * 40 + 8) for i in range(sections)]

    def offset(address):
        for virtual_size, start, raw_size, raw in spans:
            if start <= address < start + max(virtual_size, raw_size):
                return address - start + raw
        raise ValueError("address outside the sections")

    root = offset(rva)

    def entries(at):
        named, numbered = struct.unpack_from("<HH", data, root + at + 12)
        for i in range(named + numbered):
            yield struct.unpack_from("<II", data, root + at + 16 + i * 8)

    found = {}
    for kind, types in entries(0):
        for name, names in entries(types & 0x7fffffff):
            leaf = next(entries(names & 0x7fffffff))[1]
            address, size = struct.unpack_from("<II", data, root + leaf)
            found.setdefault(kind, {})[name] = data[offset(address):offset(address) + size]
    return found


def icon_file(data):
    """The first icon group as a .ico file."""
    found = resources(data)
    group = next(iter(found[GROUP_ICON].values()))
    count = struct.unpack_from("<H", group, 4)[0]
    entries, images, at = b"", b"", 6 + 16 * count
    for i in range(count):
        entry = group[6 + 14 * i:20 + 14 * i]
        image = found[ICON][struct.unpack_from("<H", entry, 12)[0]]
        entries += entry[:8] + struct.pack("<II", len(image), at)
        images += image
        at += len(image)
    return struct.pack("<HHH", 0, 1, count) + entries + images


def write(exe, out):
    ico = icon_file(Path(exe).read_bytes())
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    new = not (out / "lr2.rc").exists()
    for name, content in (("lr2.ico", ico), ("lr2.rc", b'101 ICON "lr2.ico"\n')):
        if not (out / name).exists() or (out / name).read_bytes() != content:  # unchanged files are not rebuilt
            (out / name).write_bytes(content)
    return new
