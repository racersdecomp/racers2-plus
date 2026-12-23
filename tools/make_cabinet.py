#!/usr/bin/env python3
"""Writes InstallShield archives (data1.hdr, data1.cab, data2.cab ...) of versions 5 and 6, for tools/setup_test.py.

What platform/Cabinet.cpp reads, made from the same knowledge of the format; what a real installer's archive looks like was
compared with one of version 6 (its packed files unpack, with the right checksums). Version 5, files that go over several
volumes and scrambled ones have only been tried with archives from here.
"""
import hashlib
import struct
import zlib
from pathlib import Path

SCRAMBLED, PACKED, SPLIT = 2, 4, 1


def write(folder, contents, version=6, header=True, volume=1 << 40, packed=True, scramble=False, level=6, strategy=0, end=zlib.Z_FINISH):
    """contents: {"folder/name": bytes}. volume: the most bytes in one .cab. -> how many there are"""
    wide = version > 5
    code = {5: 0x01005006, 6: 0x0100600c}[version]
    names = list(contents)
    folders = sorted({n.rpartition("/")[0] for n in names})
    start = 512  # where a volume's data begin
    vols = [{"data": bytearray(), "first": 0, "last": 0, "firsts": (0, 0, 0), "lasts": (0, 0, 0)}]
    records = []
    for index, name in enumerate(names):
        raw = contents[name]
        stored = raw
        if packed:
            out = bytearray()
            for at in range(0, len(raw), 0xc000):  # a piece must stay under 64 KB even if it does not get smaller
                c = zlib.compressobj(level, zlib.DEFLATED, -15, 8, strategy)
                piece = c.compress(raw[at:at + 0xc000]) + c.flush(end)
                out += struct.pack("<H", len(piece)) + piece
            stored = bytes(out)
        if scramble:  # what the reader undoes: ((x ^ d5) turned right by 2) - i % 47
            t = [(b + i % 0x47) & 255 for i, b in enumerate(stored)]
            stored = bytes(((v << 2 | v >> 6) & 255) ^ 0xd5 for v in t)
        if stored and len(vols[-1]["data"]) >= volume:
            vols.append({"data": bytearray(), "first": index, "last": index, "firsts": (0, 0, 0), "lasts": (0, 0, 0)})
        v = vols[-1]
        v["last"] = index
        record = [len(vols), start + len(v["data"]), (PACKED if packed else 0) | (SCRAMBLED if scramble else 0), raw, len(stored)]
        at = 0
        parts = 0
        while True:
            v = vols[-1]
            part = stored[at:at + volume - len(v["data"])]
            place = (start + len(v["data"]), len(part) if not packed else len(raw), len(part))
            v["data"] += part
            v["last"] = index
            at += len(part)
            parts += 1
            if at < len(stored) or parts > 1:
                if v["first"] == index and parts > 1:
                    v["firsts"] = place
                if at < len(stored):
                    v["lasts"] = place
            if at >= len(stored):
                break
            vols.append({"data": bytearray(), "first": index, "last": index, "firsts": (0, 0, 0), "lasts": (0, 0, 0)})
        if parts > 1:
            record[2] |= SPLIT
        elif v["first"] == index:
            v["firsts"] = (record[1], len(raw), len(stored))
        records.append(record)

    # The table: offsets, then the names, then the records.
    offsets, strings = [], bytearray(b"\0" * 4)  # no name lies at 0
    count = len(folders) + (0 if wide else len(names))
    base = (len(folders) + len(names)) * 4

    def text(t):
        strings.extend(t.replace("/", "\\").encode("latin1") + b"\0")
        return base + len(strings) - len(t) - 1
    offsets += [text(f) for f in folders]
    where = [text(n.rpartition("/")[2]) for n in names]
    rows = bytearray()
    row_base = base + len(strings)
    for index, (name, (number, offset, flags, raw, size)) in enumerate(zip(names, records)):
        f = folders.index(name.rpartition("/")[0])
        md5 = hashlib.md5(raw).digest()
        if wide:
            rows += struct.pack("<HQQQ", flags, len(raw), size, offset) + md5 + bytes(16) + struct.pack("<IH", where[index], f) + bytes(12) + \
                struct.pack("<IIBH", 0, 0, 0, number)
        else:
            offsets.append(row_base + len(rows))
            rows += struct.pack("<IIHII", where[index], f, flags, len(raw), size) + bytes(20) + struct.pack("<I", offset) + md5
    assert len(offsets) == count
    table = struct.pack(f"<{count}I", *offsets).ljust(base, b"\0") + strings + rows
    head = bytearray(0x300)
    struct.pack_into("<IIII", head, 0x0c, len(head), 0, len(table), len(table))
    struct.pack_into("<I", head, 0x1c, len(folders))
    struct.pack_into("<II", head, 0x28, len(names), row_base if wide else 0)
    description = bytes(head) + table

    folder = Path(folder)
    if header:
        (folder / "data1.hdr").write_bytes(struct.pack("<4sIIII", b"ISc(", code, 0, 512, len(description)).ljust(512, b"\0") + description)
    for number, v in enumerate(vols, 1):
        inside = number == 1 and not header
        at = start + len(v["data"]) if inside else 512 if header else 0
        q = "Q" if wide else "I"
        out = struct.pack("<4sIIII", b"ISc(", code, 0, at, len(description) if inside else 0)
        out += (struct.pack("<Q", start) if wide else struct.pack("<II", start, 0)) + struct.pack("<II", v["first"], v["last"])
        out += struct.pack(f"<6{q}", *v["firsts"], *v["lasts"])
        (folder / f"data{number}.cab").write_bytes(out.ljust(start, b"\0") + v["data"] + (description if inside else b""))
    return len(vols)
