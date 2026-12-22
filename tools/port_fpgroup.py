#!/usr/bin/env python3
"""Float grouping check of the portable build: sums and products that our exe groups differently from the original.

  python tools/port_fpgroup.py [--unit TEXT] [0xADDR ...]     needs build-port/ (tools/port.py build), capstone, pefile

The game runs the x87 at 24-bit precision, so (a + b) + c and a + (b + c) differ in the last digit. Visual C++ 6.0 regroups
an unparenthesised a + b + c as it likes; clang keeps the source's order. For each annotated function both exes are
interpreted symbolically (tools/attic/fporder.py) and every sum or product of three or more terms with the same terms on
both sides but another grouping is printed. Fix: write the original's grouping with parentheses, and "// PORT: grouped as
the original". Terms: m(0x8) = member at +8 of some object, argN, g = a global, c(..) = a constant. The order inside one
pair does not matter. Terms with equal offsets of different objects look alike (m(0x4) twice): check those by hand.
Inlined helpers show up in every caller, so fix the helper first."""
import argparse
import concurrent.futures
import json
import os
import re
from collections import Counter
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "attic")]
if __name__ == "__main__":
    os.environ["LR2_X87"] = "1"  # it reads x87 code: the x87 build
import port
import fporder as fo

ANN = re.compile(r"//\s*FUNCTION:\s*LEGORACERS2\s+(0x[0-9a-f]+)")


class Interp(fo.Interp):
    def fstep(self, s, ins, mn, ops):
        if mn in ("fcomi", "fcompi", "fucomi", "fucompi", "fcomip", "fucomip"):
            if mn[-1] == "p" or mn.endswith("pi"):
                self.pop(s)
        elif mn.startswith("fcmov"):
            pass
        else:
            super().fstep(s, ins, mn, ops)


def tree(t):
    """'+(a,*(b,c))' -> ('+', 'a', ('*', 'b', 'c')); atoms such as m(0x8) stay strings."""
    pos = 0

    def parse():
        nonlocal pos
        i = pos
        while pos < len(t) and t[pos] not in "(),":
            pos += 1
        name = t[i:pos]
        if pos < len(t) and t[pos] == "(":
            if name in ("c", "m", "g", "ld"):
                depth = 0
                while True:
                    depth += {"(": 1, ")": -1}.get(t[pos], 0)
                    pos += 1
                    if not depth:
                        return t[i:pos]
            kids = []
            while t[pos] != ")":
                pos += 1
                kids.append(parse())
            pos += 1
            return (name, *kids)
        return name

    return parse()


def flat(x):
    """The value without its grouping: a sum is its signed terms, a product its factors."""
    if isinstance(x, str):
        return x
    if x[0] in "+-" or x[0] == "neg":
        return "sum[" + " ".join(sorted(s + flat(k) for s, k in terms(x, "+"))) + "]"
    if x[0] == "*":
        return "prod[" + " ".join(sorted(flat(k) for k in factors(x))) + "]"
    return f"{x[0]}({','.join(flat(k) for k in x[1:])})"


def terms(x, sign):
    other = "-" if sign == "+" else "+"
    if isinstance(x, tuple) and x[0] == "+":
        return terms(x[1], sign) + terms(x[2], sign)
    if isinstance(x, tuple) and x[0] == "-" and len(x) == 3:
        return terms(x[1], sign) + terms(x[2], other)
    if isinstance(x, tuple) and x[0] == "neg":
        return terms(x[1], other)
    return [(sign, x)]


def factors(x):
    return factors(x[1]) + factors(x[2]) if isinstance(x, tuple) and x[0] == "*" else [x]


def group(x, top=True, sign="+"):
    """The grouping of this sum / product alone (its terms flattened), order inside a pair ignored."""
    if isinstance(x, tuple) and x[0] in ("+", "-", "neg"):
        if x[0] == "neg":
            return group(x[1], top, "-" if sign == "+" else "+")
        o = sign if x[0] == "+" else ("-" if sign == "+" else "+")
        return "(" + "  ".join(sorted((group(x[1], False, sign), group(x[2], False, o)))) + ")"
    return sign + flat(x)


def pgroup(x):
    if isinstance(x, tuple) and x[0] == "*":
        return "(" + " * ".join(sorted((pgroup(x[1]), pgroup(x[2])))) + ")"
    return flat(x)


def chains(x, out, parent=""):
    """Every maximal sum / product with three or more terms -> {flat: set of groupings}."""
    if isinstance(x, str):
        return
    kind = "+" if x[0] in ("+", "-", "neg") else x[0]
    if kind != parent and kind in "+*":
        n = len(terms(x, "+")) if kind == "+" else len(factors(x))
        if n > 2:
            out.setdefault(flat(x), set()).add(group(x) if kind == "+" else pgroup(x))
    for k in x[1:]:
        chains(k, out, kind)


def function_chains(img, ins):
    out = {}
    for _, v, _ in Interp(img, ins, "").run():
        try:
            chains(tree(v), out)
        except (IndexError, RecursionError):
            pass
    return out


def our_functions():
    """(source file name, definition line) -> (address, size, name) of the functions in our exe."""
    text = {}
    for l in port.MAP.read_text(errors="replace").splitlines():
        m = re.match(r"\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8,16})\s", l)
        if m:
            text.setdefault(int(m[2], 16), m[1])
    addrs = sorted(text)
    p = subprocess.run([port.native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={port.EXE}", "--output-style=JSON", "--no-inlines"],
                       input="\n".join(map(hex, addrs)), capture_output=True, text=True)
    out = {}
    for i, l in enumerate(p.stdout.splitlines()):
        y = (json.loads(l).get("Symbol") or [{}])[0]
        if y.get("StartLine"):
            f = y.get("StartFileName") or y["FileName"]
            end = addrs[i + 1] if i + 1 < len(addrs) else addrs[i] + 64
            out.setdefault((f.replace("\\", "/").removeprefix(ROOT.as_posix() + "/src/"), y["StartLine"]), (addrs[i], end - addrs[i], y["FunctionName"]))
    return out


IMAGES = []


def constants(img, ins, ops="f"):
    """The float constants a function's x87 instructions (those starting with ops) read from the exe's read-only data."""
    out = set()
    for i in ins:
        m = re.fullmatch(r"dword ptr \[(0x[0-9a-f]+)\]", i.op_str)
        if m and i.mnemonic.startswith(ops) and not i.mnemonic.startswith("fi"):
            b = img.read(int(m[1], 16), 4)
            sec = img.sec(int(m[1], 16))
            if b and sec and not sec[5] & 0x80000000:  # not writable
                out.add(int.from_bytes(b, "little"))
    return out


def dots(ins):
    """The order of the three products in each x*a + y*b + z*c of a function, from a straight-line run over its x87 code:
    "xz.y" = (x + z) + y. The axis of a product comes from operands at three consecutive offsets of one base."""
    mem = re.compile(r"(dword|qword|xword) ptr \[(\w+)(?: ([+-]) (0x[0-9a-f]+|\d+))?\]")
    st, out = [], []

    def get(i):
        while len(st) <= i:
            st.insert(0, ("?", frozenset(), ()))
        return st[-1 - i]

    def leaf(op):
        m = mem.fullmatch(op)
        if m and m[2][0] in "e":
            return ("v", frozenset([(m[2], int(m[4] or "0", 0) * (-1 if m[3] == "-" else 1))]), ())
        return ("v", frozenset(), ())

    def combine(k, a, b):
        if k == "*":
            return ("*", a[1] | b[1], ())
        if k == "+":
            t = (a[2] if a[0] == "+" else (a,)) + (b[2] if b[0] == "+" else (b,))
            v = ("+", a[1] | b[1], t)
            if len(t) == 3 and all(x[0] == "*" for x in t):
                pair, last = (a[2], b) if a[0] == "+" else (b[2], a)
                found = {}
                for base, o in sorted(last[1]):
                    for order in ((o - 8, o - 4), (o - 4, o + 4), (o + 4, o + 8)):
                        for p, q in ((pair[0], pair[1]), (pair[1], pair[0])):
                            if (base, order[0]) in p[1] and (base, order[1]) in q[1]:
                                found.setdefault(base in ("esp", "ebp"), set()).add(
                                    {-8: "xy.z", -4: "xz.y", 4: "yz.x"}[order[0] - o])
                # a cross product mixes the axes of its operands: the plain vector's member offsets decide,
                # and an order that is still ambiguous is written as "?"
                names = found.get(False) or found.get(True)
                if names:
                    out.append(names.pop() if len(names) == 1 else "?")
            return v
        return ("v", a[1] | b[1], ())

    for i in ins:
        mn, op = i.mnemonic, i.op_str
        if mn == "call":
            continue
        if mn[0] != "f" or mn in ("fnstsw", "fldcw", "fnstcw", "fchs", "fabs", "fsqrt", "fsin", "fcos"):
            continue
        n = re.fullmatch(r"(?:st\(0\), )?st\((\d)\)", op)
        if mn in ("fld", "fild"):
            st.append(get(int(n[1])) if n else leaf(op) if mn == "fld" else ("v", frozenset(), ()))
        elif mn in ("fldz", "fld1", "fldpi"):
            st.append(("v", frozenset(), ()))
        elif mn == "fxch":
            k = int(n[1]) if n else 1
            get(k)
            st[-1], st[-1 - k] = st[-1 - k], st[-1]
        elif mn in ("fst", "fstp"):
            v = get(0)
            if n:
                get(int(n[1]))
                st[-1 - int(n[1])] = v
            if mn == "fstp":
                st.pop()
        elif mn[:4] in ("fmul", "fadd", "fsub", "fdiv"):
            k = {"fmul": "*", "fadd": "+"}.get(mn[:4], "v")
            m = re.fullmatch(r"st\((\d)\)(?:, st\((\d)\))?", op)
            if mn.endswith("p"):
                t = int(m[1]) if m else 1
                get(t)
                st[-1 - t] = combine(k, st[-1 - t], st[-1])
                st.pop()
            elif m:
                t, u = (int(m[1]), int(m[2])) if m[2] else (0, int(m[1]))
                get(max(t, u))
                st[-1 - t] = combine(k, st[-1 - t], st[-1 - u])
            else:
                get(0)
                st[-1] = combine(k, st[-1], leaf(op))
        elif mn.startswith("fcom") or mn.startswith("fucom"):
            get(1)
            for _ in range(2 if mn.endswith("pp") else 1 if mn.endswith("p") else 0):
                st.pop()
    return out


def trig(ins):
    """fsin, fcos, fptan, fpatan in this function: "fsin:float" when the result is stored as a float at once, else "fsin:64"."""
    out = []
    for a, i in enumerate(ins):
        if i.mnemonic in ("fsin", "fcos", "fptan", "fpatan"):
            n = next((n for n in ins[a + 1:a + 12] if n.mnemonic[0] == "f" and n.mnemonic != "fxch" and n.op_str != "st(0)"), None)
            stored = n is not None and n.mnemonic in ("fst", "fstp") and n.op_str.startswith("dword")
            out.append(i.mnemonic + (":float" if stored else ":64"))
    return out


def f32(x):
    return struct.unpack("<f", struct.pack("<I", x))[0]


def r32(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def fl(x):
    return f"{f32(x):.9g}"


def compare(job):
    """(label, original address, our address, our size) -> report lines"""
    label, o, u, size = job
    if not IMAGES:
        IMAGES.extend((fo.Image(port.config()["game"]), fo.Image(str(port.EXE))))
    io, iu = fo.disasm_func(IMAGES[0], o), list(fo.MD.disasm(IMAGES[1].read(u, size) or b"", u))
    ko, ku = constants(IMAGES[0], io), constants(IMAGES[1], iu)
    const = [f"    constant: original {fl(x)}, ours {fl(y)}" for x in sorted(ko - ku) for y in sorted(ku - ko) if abs(x - y) < 9]
    mul = constants(IMAGES[0], io, "fmul")
    for x in sorted(constants(IMAGES[1], iu, "fdiv") - constants(IMAGES[0], io, "fdiv")):
        if any(abs(m - r32(1.0 / f32(x))) < 2 for m in mul if f32(x)):
            const.append(f"    division: original multiplies by 1 / {fl(x)}")
    to, tu = trig(io), trig(iu)
    if to and tu and sorted(to) != sorted(tu):
        const.append(f"    rounding: original {' '.join(to)}\n              ours     {' '.join(tu)}")
    do, du = dots(io), dots(iu)
    if len(do) == len(du) and sum((Counter(do) - Counter(du)).values()) > du.count("?") + do.count("?"):
        const.append(f"    dot products, in code order: original {' '.join(do)}\n                                 ours     {' '.join(du)}")
    co = function_chains(IMAGES[0], io)
    cu = function_chains(IMAGES[1], iu) if co else {}
    rows = [(co[k], cu[k]) for k in co if k in cu and not co[k] & cu[k]
            and not re.search(r"\b(out|arg)\d|phi", k)]  # their numbering differs between the two exes
    return [label] * bool(rows or const) + const + [f"    original {' or '.join(sorted(x))}\n    ours     {' or '.join(sorted(y))}" for x, y in rows]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("addr", nargs="*", help="only these functions (original addresses)")
    ap.add_argument("--unit", default="", help="only source files whose path contains this")
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 4) * 3 // 4))
    a = ap.parse_args()
    want = {int(x, 16) for x in a.addr}
    funcs = our_functions()
    jobs = []
    for f in sorted(list((ROOT / "src").rglob("*.cpp")) + list((ROOT / "src").rglob("*.h"))):
        rel = f.relative_to(ROOT / "src").as_posix()
        if a.unit not in rel:
            continue
        for i, l in enumerate(f.read_text(errors="replace").splitlines(), 1):
            m = ANN.match(l.strip())
            if m and (not want or int(m[1], 16) in want):
                hit = next((funcs[(rel, k)] for k in range(i + 1, i + 6) if (rel, k) in funcs), None)
                if hit:
                    jobs.append((f"{rel}:{i + 1} {m[1]} {hit[2]}", int(m[1], 16), hit[0], hit[1]))
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(max(1, min(a.j, len(jobs) // 20 + 1))) as ex:
        for out in ex.map(compare, jobs, chunksize=20):
            if out:
                bad += 1
                print("\n".join(out))
    print(f"{len(jobs)} functions compared, {bad} with another grouping, constant, division, rounding or dot order")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
