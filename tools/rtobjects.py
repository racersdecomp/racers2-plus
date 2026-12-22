#!/usr/bin/env python3
"""The object part of the state trace (son462): which dwords of which game objects are compared, frame by frame.

  python tools/rtobjects.py          write tools/rtobjects.txt again (needs a configured build-port/; about 40 s)

The hook (hook/hookmain.cpp) walks the game's main object list every frame. An object whose vtable is one of the
classes in tools/rtobjects.txt adds the class's dwords to that class's hash; the trace gets (count, hash) per class.
The table is generated from clang's record layouts of our build, whose offsets are the original's (port_layout.py):

- numbers, enums, bools, vectors, quaternions and matrices are compared bit for bit (bytes by mask; padding is not);
- a pointer to another object of the list is compared as that object's position in the list (the owner of a weapon,
  the AI's target car); any other pointer only as null / not null;
- char arrays (names, never-read gaps) are left out, and so are the members in SKIP below.

A class without a VTABLE annotation is only counted (o.other)."""
import concurrent.futures
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / "tools" / "rtobjects.txt"

# Objects reached through a pointer member instead of the list: (class, member) -> class of the pointee.
FOLLOW = {("cLegoCar", "m_Wheels"): "cLegoWheel", ("cLegoRacer", "m_pGhostCar"): "cRacerGhostCar"}
# Not compared, with the reason. "Class.member" (the declaring class; a prefix of the dotted member path).
SKIP = {
    "cRacerGhostCar.m_Entries": "18000 recorded frames: the playback position and the interpolated pose are compared",
    "cWeaponsManager.m_MorePairs": "the port's longer weapon table: the original has no such memory",
}
# Bit fields: "Class.member" -> the mask of the dword (the member itself is then given in SKIP or here once).
BITS = {"cAtomPhysics.PathedMobile": 3}
# Uninitialised memory, not state: what it holds differs from the original's heap by itself.
SKIP.update({
    "cAtomPhysics.FoundContact": "compared with PathedMobile (BITS)",
    "cAtomPhysics.Pad": "bit field padding",
    "sPlayerName.Chars": "what follows the name's terminator",
    "cLegoUniqueBlocks.m_Bricks": "the brick catalogue; unused slots and variants are never written",
    "cOverlayManager.Overlays": "what is drawn (--draws compares it); unused fields are never written",
    "cOverlayManager.TextStrings": "as Overlays",
    "cSplineSkeleton.m_RunSpeed": "read past the end of a shorter level record, in both exes",
    "cCinematicCamera.m_TrackDirection": "written only for a camera that follows a track",
    # cThrusterMobile builds its steam points from a description on the stack without a position (FIXES.md): the
    # position is whatever the stack held until the point is attached, and the culling radius stays what came of it.
    "cSteamPoint.m_Radius": "from unwritten stack memory for a thruster's steam",
    "cSteamPoint.m_Centre": "as m_Radius",
    "sInitSteamPoint.m_Pos": "as m_Radius",
    "sInitSteamPoint.m_StartAsleep": "as m_Radius",
})
PRIM = {"float": 4, "double": 8, "int": 4, "unsigned int": 4, "long": 4, "unsigned long": 4, "short": 2,
        "unsigned short": 2, "char": 1, "unsigned char": 1, "signed char": 1, "_Bool": 1, "bool": 1, "wchar_t": 2}


def layouts():
    """{type name without class / struct: (size, [(offset, type, member or None)])} of all game units."""
    import port_layout as pl
    cache = os.environ.get("LR2_LAYOUT_CACHE")  # for working on this script: reuse one set of dumps
    if cache and os.path.exists(cache):
        return json.loads(Path(cache).read_text())
    db = json.loads((ROOT / "build-port" / "compile_commands.json").read_text())
    db = [e for e in db if re.search(r"/src/(Game Code|Engine)/", e["file"].replace("\\", "/"))]
    out = {}
    with concurrent.futures.ThreadPoolExecutor(3) as ex:
        for r, rc, err in ex.map(lambda e: pl.dump(e, []), db):
            if rc:
                sys.exit(f"rtobjects: a layout dump failed: {err[-2000:]}")
            for name, (size, rows) in r.items():
                key = re.sub(r"^(class|struct|union) ", "", name)
                members = []
                for off, what in rows:
                    if what == "vptr":
                        members.append((off, "vptr", None))
                    elif re.match(r"^(class|struct|union) [^*&\[]+$", what) and len(what.split()) == 2:
                        members.append((off, what.split()[1], None))  # a base
                    else:
                        t, m = what.rsplit(" ", 1)
                        members.append((off, t, m))
                out.setdefault(key, (size, members))
    if cache:
        Path(cache).write_text(json.dumps(out))
    return out


def vtables():
    """{class: original address of its primary vtable} from the // VTABLE: annotations."""
    out = {}
    for f in sorted([*(ROOT / "src").rglob("*.h"), *(ROOT / "src").rglob("*.cpp")]):
        pending = []
        for line in f.read_text(errors="replace").splitlines():
            m = re.match(r"\s*// VTABLE: LEGORACERS2 (0x[0-9a-f]+)\s*(\S*)", line)
            if m:
                pending.append((int(m[1], 16), m[2]))
                continue
            if not pending or line.lstrip().startswith("//"):
                continue
            c = re.match(r"\s*(?:class|struct)\s+(\w+)", line)
            if c:
                main = [a for a, tag in pending if tag in ("", "cObject")] or [pending[0][0]]
                out.setdefault(c[1], main[0])
            pending = []
    return out


def mangled(name):
    return f"__ZTV{len(name)}{name}"


class Flat:
    def __init__(self, lay):
        self.lay = lay
        self.unknown = set()

    def bases(self, name):
        for off, t, m in self.lay.get(name, (0, []))[1]:
            if m is None and t != "vptr":
                yield t
                yield from self.bases(t)

    def record(self, name, at, path, out):
        """Append (offset, bytes, kind, dotted member) for every compared member of record `name` placed at `at`."""
        size, members = self.lay[name]
        offs = sorted({o for o, _, _ in members} | {size})
        for off, t, m in members:
            if t == "vptr":
                continue
            end = next((o for o in offs if o > off), size)
            if m is None:  # a base, or an anonymous union: its bytes as they are
                if t in self.lay:
                    self.record(t, at + off, path, out)
                else:
                    self.unknown.add(t)
                    out.append((at + off, end - off, "i", f"{path}(anon{off:x})"))
                continue
            if f"{name}.{m}" in SKIP:
                continue
            if f"{name}.{m}" in BITS:  # bit fields share their dword: the named bits only
                out.append((at + off, 4, BITS[f"{name}.{m}"], path + m))
                continue
            self.member(t, m, at + off, end - off, path + m, out)

    def member(self, t, m, at, extent, path, out):
        t = t.strip()
        arr = re.match(r"^(.*?)((?:\[\d+\])+)$", t)
        if arr:
            elem, n = arr[1].strip(), 1
            for d in re.findall(r"\d+", arr[2]):
                n *= int(d)
            if elem in ("char", "unsigned char", "signed char") and n > 4:
                return  # names and unnamed gaps
            step = self.size(elem, extent // n if n else 0)
            for i in range(n):
                self.member(elem, m, at + i * step, step, f"{path}[{i}]", out)
            return
        if t.endswith("*") or "(*)" in t:
            out.append((at, 4, "p", path))
            return
        if t.endswith("&"):
            return
        t = re.sub(r"^(const|volatile) ", "", t)
        bare = re.sub(r"^(class|struct|union|enum) ", "", t)
        if bare == "String24":
            return  # a name: what follows its terminator is whatever was there
        if bare in PRIM:
            out.append((at, PRIM[bare], "f" if bare == "float" else "i", path))
        elif t.startswith("enum ") or (bare not in self.lay and re.match(r"e[A-Z]", bare)):
            out.append((at, min(extent, 4), "i", path))
        elif bare in self.lay:
            self.record(bare, at, path + ".", out)
        else:
            self.unknown.add(t)

    def size(self, t, guess):
        bare = re.sub(r"^(class|struct|union|enum) ", "", t)
        if t.endswith("*"):
            return 4
        if bare in PRIM:
            return PRIM[bare]
        return self.lay[bare][0] if bare in self.lay else guess or 4


def dwords(fields):
    """[(offset of a dword, mask of the compared bytes, is a pointer)] of a flattened class."""
    mask = {}
    for off, n, kind, _ in fields:
        for b in range(off, off + n):
            key = (b & ~3, kind == "p")
            byte = kind >> 8 * (b - off) & 0xff if isinstance(kind, int) else 0xff
            mask[key] = mask.get(key, 0) | byte << 8 * (b & 3)
    return sorted((o, m, p) for (o, p), m in mask.items())


def ranges(words):
    """The dwords as text: OFFSET, OFFSET-LAST (a run of whole values), OFFSET:MASK, *OFFSET (a pointer)."""
    out, run = [], []

    def flush():
        if run:
            out.append(f"{run[0]:x}" + (f"-{run[-1]:x}" if len(run) > 1 else ""))
            run.clear()

    for o, m, p in words:
        if m == 0xffffffff and not p:
            if run and o != run[-1] + 4:
                flush()
            run.append(o)
        else:
            flush()
            out.append(f"*{o:x}" if p else f"{o:x}:{m:x}")
    flush()
    return out


def generate():
    lay, vt = layouts(), vtables()
    flat = Flat(lay)
    classes = sorted(c for c in vt if c in lay and ("cObject" in flat.bases(c) or c == "cObject"))
    extra = sorted(set(FOLLOW.values()) - set(classes))
    lines = ["# Generated by tools/rtobjects.py: do not edit. class NAME VTABLE (0 = only reached by follow), then its",
             "# compared dwords: OFFSET[-LAST] values, OFFSET:MASK some bytes, *OFFSET a pointer; follow OFFSET COUNT CLASS."]
    for c in classes + extra:
        fields = []
        flat.record(c, 0, "", fields)
        words = dwords(fields)
        lines.append(f"class {c} {vt[c] if c in classes else 0:#x}")
        lines.append("d " + " ".join(ranges(words)))
        for (owner, member), target in FOLLOW.items():
            if owner == c or owner in flat.bases(c):
                got = [o for o, n, k, path in fields if k == "p" and re.sub(r"\[\d+\]", "", path) == member]
                if got:
                    lines.append(f"follow {got[0]:x} {len(got)} {target}")
    TABLE.write_text("\n".join(lines) + "\n", newline="\n")
    print(f"{TABLE.name}: {len(classes)} classes; unknown member types left out: {sorted(flat.unknown) or 'none'}")


def load():
    """-> [{name, vtable, words: [(offset, mask, pointer)], follow: [(offset, count, class)]}]"""
    out = []
    for line in TABLE.read_text().splitlines():
        p = line.split()
        if not p or p[0] == "#":
            continue
        if p[0] == "class":
            out.append({"name": p[1], "vtable": int(p[2], 16), "words": [], "follow": []})
        elif p[0] == "d":
            for w in p[1:]:
                o, _, m = w.lstrip("*").partition(":")
                o, _, last = o.partition("-")
                out[-1]["words"] += [(x, int(m, 16) if m else 0xffffffff, w[0] == "*")
                                     for x in range(int(o, 16), int(last or o, 16) + 4, 4)]
        elif p[0] == "follow":
            out[-1]["follow"].append((int(p[1], 16), int(p[2]), p[3]))
    return out


def names(classes):
    """{class: {dword offset: [(kind, byte in the dword, member)]}} for these classes (for reports; reads the layouts)."""
    flat = Flat(layouts())
    out = {}
    for c in classes:
        fields = []
        flat.record(c, 0, "", fields)
        for o, n, k, path in sorted(fields):
            out.setdefault(c, {}).setdefault(o & ~3, []).append((k, o & 3, path))
    return out


if __name__ == "__main__":
    sys.path.insert(0, str(ROOT / "tools"))
    generate()
