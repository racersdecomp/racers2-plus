#!/usr/bin/env python3
"""Every trig site of the original exe and what happens to its result there.

  python tools/port_trigsites.py [0xFUNCTION ...]     needs the original exe (tools/port.py setup), capstone, pefile

The list comes from the original's code, not from the sources: a linear disassembly of .text finds every fsin, fcos,
fsincos, fptan, fpatan and every call of a function that holds one (the CRT's acos, ...). Per site the result is followed
along the x87 stack: "raw@A" = the instruction at A consumes the unrounded value (the source must use it as an expression
or keep it in an ExtFloat), "f32@A" = it is rounded into a float there (float x = ..., F32 where clang would keep it),
"f32keep@A" = stored as a float while the register stays unrounded (later raw@ uses then use the unrounded one). Jumps are
not followed: a "?" means the trace crossed one, read the code. A byte search reports opcodes the sweep did not decode."""
import bisect
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "attic")]
import capstone
import port
import fporder as fo

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MD.skipdata = True
TRIG = {"fsin": b"\xd9\xfe", "fcos": b"\xd9\xff", "fsincos": b"\xd9\xfb", "fptan": b"\xd9\xf2", "fpatan": b"\xd9\xf3"}


def annotations():
    out = {}
    for p in (ROOT / "src").rglob("*"):
        if p.suffix not in (".cpp", ".h"):
            continue
        lines = p.read_text(errors="replace").splitlines()
        for i, l in enumerate(lines):
            m = re.match(r"\s*//\s*(\w+):\s*LEGORACERS2\s+(0x[0-9a-fA-F]+)", l)
            if m:
                name = next((x.strip() for x in lines[i + 1:i + 6] if x.strip() and not re.match(r"\s*//\s*\w+:", x)), "")
                out.setdefault(int(m.group(2), 16), (m.group(1), name.lstrip("/ "), f"{p.relative_to(ROOT).as_posix()}:{i + 1}"))
    return out


def regs(op):
    return [int(x) if x else 0 for x in re.findall(r"st(?:\((\d)\))?", op)]


def follow(ins, k, start):
    """Consumers of the value(s) the trig instruction ins[k] leaves; start = the stack positions that hold it."""
    raw, events, jumped = set(start), [], False
    for i in ins[k + 1:k + 400]:
        if not raw:
            break
        m, op, at = i.mnemonic, i.op_str, f"{i.address:#x}"
        if m.startswith("j") or m.startswith("ret"):
            events.append("?" + m + "@" + at)
            if m.startswith("ret"):
                if 0 in raw:
                    events.append("returned")
                break
            jumped = True
            continue
        if m == "call":
            events.append("call@" + at + ("(raw in st)" if raw else ""))
            break
        if not m.startswith("f") or m in ("fnstsw", "fstsw", "fldcw", "fnstcw", "fwait"):
            continue
        r, mem = regs(op), "[" in op
        size = "f32" if "dword" in op else "f64" if "qword" in op else "f80" if "xword" in op else ""
        pop = m.endswith("p") and m not in ("fsqrtp",)
        if m in ("fld", "fild", "fld1", "fldz", "fldpi", "fldl2e", "fldl2t", "fldlg2", "fldln2"):
            was = m == "fld" and not mem and r[0] in raw
            raw = {x + 1 for x in raw} | ({0} if was else set())
        elif m in ("fst", "fstp", "fist", "fistp"):
            if mem:
                if 0 in raw:
                    events.append((size + ("keep" if m in ("fst", "fist") else "") if m[1] != "i" else "int") + "@" + at)
            else:
                d = r[0]
                raw = (raw - {d}) | ({d} if 0 in raw else set())
            if m.endswith("p"):
                raw = {x - 1 for x in raw if x > 0}
        elif m == "fxch":
            d = r[0] if r else 1
            raw = {d if x == 0 else 0 if x == d else x for x in raw}
        elif m in ("fchs", "fabs"):
            pass
        elif m in ("fsin", "fcos", "fsqrt", "frndint", "f2xm1", "fptan", "fsincos", "ftst"):
            if 0 in raw:
                events.append("raw@" + at + f"({m})")
                raw.discard(0)
            if m in ("fptan", "fsincos"):
                raw = {x + 1 for x in raw}
        elif m in ("fpatan", "fyl2x"):
            if raw & {0, 1}:
                events.append("raw@" + at + f"({m})")
            raw = {x - 1 for x in raw if x > 1}
        elif m.startswith("fcom") or m.startswith("fucom"):
            used = {0} | ({r[0] if r else 1} if not mem else set())
            if raw & used:
                events.append("raw@" + at + "(cmp)")
            for _ in range(2 if m.endswith("pp") else 1 if pop else 0):
                raw = {x - 1 for x in raw if x > 0}
        else:  # arithmetic: fadd fsub fsubr fmul fdiv fdivr, their p and i forms
            if mem:
                used, dest = {0}, 0
            elif pop:
                dest = r[0] if r else 1
                used = {0, dest}
            elif len(r) == 2:
                dest, used = r[0], set(r)
            else:
                dest, used = 0, {0, r[0] if r else 1}
            if raw & used:
                events.append("raw@" + at + f"({m}" + (" m" + size[1:] if mem else "") + ("" if mem else " both" if len(raw & used) > 1 else "") + ")")
            raw.discard(dest)
            if pop:
                raw = {x - 1 for x in raw if x > 0}
    if raw:
        events.append("live in st" + ",".join(map(str, sorted(raw))))
    return events


def main():
    want = {int(a, 16) for a in sys.argv[1:]}
    img = fo.Image(port.config()["game"])
    text = next(s for s in img.secs if s[4] == ".text")
    ins = list(MD.disasm(bytes(img.data[text[2]:text[2] + text[3]]), text[0]))
    addr = [i.address for i in ins]
    ann = annotations()
    starts = sorted(ann)

    def owner(a):
        j = bisect.bisect_right(starts, a) - 1
        return starts[j] if j >= 0 else 0

    seen = {i.address for i in ins if i.mnemonic in TRIG}
    for name, code in TRIG.items():
        data, p = img.read(text[0], text[3]), -1
        while (p := data.find(code, p + 1)) >= 0:
            if text[0] + p not in seen:
                print(f"# bytes of {name} at {text[0] + p:#x}: not decoded as an instruction (in {owner(text[0] + p):#x})")
    sites = [(k, i.mnemonic) for k, i in enumerate(ins) if i.mnemonic in TRIG]
    # functions that are trig themselves (the CRT): report their callers
    lib = {owner(ins[k].address) for k, m in sites if ann.get(owner(ins[k].address), ("LIBRARY",))[0] == "LIBRARY"}
    calls = {int(i.op_str, 16): 0 for i in ins if i.mnemonic == "call" and i.op_str.startswith("0x")}
    fstarts = sorted(set(starts) | set(calls))

    def fstart(a):
        return fstarts[bisect.bisect_right(fstarts, a) - 1]

    crt = {fstart(ins[k].address) for k, _ in sites if owner(ins[k].address) in lib or ins[k].address >= 0x510000}
    for k, i in enumerate(ins):
        if i.mnemonic in ("call", "jmp") and i.op_str.startswith("0x") and int(i.op_str, 16) in crt and i.address < 0x510000:
            sites.append((k, f"call {int(i.op_str, 16):#x}"))
    last = None
    for k, what in sorted(sites):
        a = ins[k].address
        f = owner(a)
        if want and f not in want:
            continue
        if a >= 0x510000 and not what.startswith("call"):
            f = fstart(a)
        if f != last:
            kind, name, where = ann.get(f, ("?", "not annotated", ""))
            print(f"\n{f:#x} {kind} {name}  {where}")
            last = f
        start = [1] if what == "fptan" else [0, 1] if what == "fsincos" else [0]
        print(f"  {a:#x} {what}: {' '.join(follow(ins, k, start)) or 'dropped'}")


if __name__ == "__main__":
    main()
