#!/usr/bin/env python3
"""Argument and operand order: VC6 and clang evaluate the operands of one expression in different orders, which matters when
they have side effects. Lists such expressions of src/ (call and constructor arguments with the object of a method call,
binary operators, subscripts) from clang's AST dump of every unit of build-port/compile_commands.json (about 1 minute).

  python tools/port_argorder.py          two or more operands have side effects
  python tools/port_argorder.py --one    one has, and another operand names a variable or member it names (noisy)

A side effect is ++, --, an assignment, new, or a call that is not a const method or in PURE; `FUN_x | FUN_y` in the output
are the calls per operand. A const method that changes something and a constructor with side effects are not seen."""
import collections, json, multiprocessing, re, shlex, subprocess, sys
from pathlib import Path

WT = Path(__file__).resolve().parent.parent
SRC = str(WT / "src").replace("\\", "/").lower()
LOC = re.compile(r"(?:([A-Za-z]:[^:<>]*(?:[\\/])[^:<>]*)|line|col):(\d+)(?::(\d+))?")
NODE = re.compile(r"^([ |`-]*)(\w+)(?: (0x[0-9a-f]+))?")
ONE = "--one" in sys.argv
PURE = set("""sqrtf sinf cosf tanf atanf atan2f acosf asinf fabsf fabs floorf ceilf fmodf powf sqrt sin cos abs labs strlen
strcmp _stricmp strncmp _strnicmp wcslen F32 memcmp""".split())


class N:
    __slots__ = ("kind", "text", "id", "kids", "file", "line")

    def __init__(self, kind, text, id_, file, line):
        self.kind, self.text, self.id, self.file, self.line, self.kids = kind, text, id_, file, line, []


def unit(cmd):
    out = re.sub(r" -o .*$", "", cmd["command"]).replace(" -g ", " ")
    out += f' -fsyntax-only -Xclang -ast-dump -fno-color-diagnostics "{cmd["file"]}"'
    p = subprocess.Popen(out, cwd=cmd["directory"], stdout=subprocess.PIPE, text=True, errors="replace")
    decls, roots, stack, file, line, base = {}, [], [], "", 0, None
    for s in p.stdout:
        m = NODE.match(s)
        if not m:
            continue
        depth, kind = len(m[1]) // 2, m[2]
        here = None
        for lm in LOC.finditer(s.split("'", 1)[0], m.end()):
            word = lm[0].split(":")[0]
            if word == "col":
                pass
            elif word == "line":
                line = int(lm[2])
            else:
                file, line = lm[1].replace("\\", "/"), int(lm[2])
            here = here or (file, line)
        here = here or (file, line)
        if kind.endswith("Decl") and m[3] and ("Method" in kind or "Function" in kind or "Constructor" in kind):
            t = re.search(r" (\w+|operator\S+) '([^']*)'", s)
            if t:
                decls[m[3]] = (t[1], t[2])
        if base is not None and depth <= base:
            base, stack = None, []
        if base is None:
            if kind in ("FunctionDecl", "CXXMethodDecl", "CXXConstructorDecl", "CXXDestructorDecl") \
                    and here[0].lower().startswith(SRC):
                base = depth
                roots.append(N(kind, s, m[3], *here))
                stack = [roots[-1]]
            continue
        node = N(kind, s, m[3], *here)
        del stack[depth - base:]
        stack[-1].kids.append(node)
        stack.append(node)
    p.wait()
    found = {}
    for r in roots:
        walk(r, decls, found)
    return p.returncode, found


def callee(n, decls):
    """(name, type) of the function a call node calls"""
    todo = [n.kids[0]] if n.kids else []
    while todo:
        c = todo.pop()
        if c.kind == "MemberExpr":
            m = re.search(r"(?:->|\.)(\S+) (0x[0-9a-f]+)", c.text)
            if m:
                return decls.get(m[2], (m[1], "?"))
        if c.kind == "DeclRefExpr":
            m = re.search(r"(?:Function|CXXMethod) (0x[0-9a-f]+) '([^']*)' '([^']*)'", c.text)
            if m:
                return m[2], m[3]
        todo += c.kids[:1]
    return "(pointer)", "?"


def effects(n, decls):
    """names of the side effects somewhere inside n"""
    out = []
    if n.kind in ("CallExpr", "CXXMemberCallExpr", "CXXOperatorCallExpr"):
        name, t = callee(n, decls)
        params = t[t.find("("):]
        const_method = params.rstrip().endswith("const")
        writes_args = re.search(r"(?<!const )(?<![\w:])[\w:]+ [*&]+(?=[,)])", params.replace("const ", "const_"))
        if name not in PURE and not (const_method and not writes_args):
            if not (name.startswith("operator") and name[8:] in ("+", "-", "*", "/", "[]", "==", "!=", "<", ">")):
                out.append(name)
    elif n.kind == "UnaryOperator" and re.search(r"'(\+\+|--)'", n.text):
        out.append("++")
    elif n.kind in ("CompoundAssignOperator",) or (n.kind == "BinaryOperator" and "'='" in n.text):
        out.append("=")
    elif n.kind == "CXXNewExpr":
        out.append("new")
    for k in n.kids:
        out += effects(k, decls)
    return out


def refs(n):
    """names of the variables and data members read or written in n"""
    out = set()
    if n.kind == "DeclRefExpr":
        m = re.search(r" (?:Var|ParmVar) 0x[0-9a-f]+ '([^']*)'", n.text)
        if m:
            out.add(m[1])
    elif n.kind == "MemberExpr" and "bound member" not in n.text:
        m = re.search(r"(?:->|\.)(\w+) 0x", n.text)
        if m:
            out.add(m[1])
    for k in n.kids:
        out |= refs(k)
    return out


def walk(n, decls, found):
    ops, how = None, None
    if n.kind in ("CallExpr", "CXXOperatorCallExpr"):
        ops, how = n.kids[1:], callee(n, decls)[0]
    elif n.kind == "CXXMemberCallExpr" and n.kids:
        obj = n.kids[0]
        while obj.kind != "MemberExpr" and obj.kids:
            obj = obj.kids[0]
        ops, how = obj.kids[:1] + n.kids[1:], callee(n, decls)[0]
    elif n.kind in ("CXXConstructExpr", "CXXTemporaryObjectExpr") and "list" not in n.text:
        ops, how = n.kids, "constructor"
    elif n.kind == "BinaryOperator":
        op = re.findall(r"'([^']*)'", n.text)[-1]
        if op not in (",", "&&", "||"):
            ops, how = n.kids, "operator " + op
    elif n.kind in ("CompoundAssignOperator", "ArraySubscriptExpr"):
        ops, how = n.kids, n.kind
    if ops and len(ops) > 1:
        eff = [sorted(set(effects(o, decls))) for o in ops]
        if sum(bool(e) for e in eff) > 1 and not ONE:
            found[(n.file, n.line, how)] = [e for e in eff if e]
        if ONE and sum(bool(e) for e in eff) == 1:
            i = next(i for i, e in enumerate(eff) if e)
            bad = [x for x in eff[i] if not re.match(r"Get|Is|operator|Dot|AbsBits|FloatToInt|port_|FUN_inline_(Get|Desc)|Instance|gRandom", x)]
            shared = refs(ops[i]) & set().union(*[refs(o) for j, o in enumerate(ops) if j != i])
            if bad and shared:
                found[(n.file, n.line, how)] = [bad, sorted(shared)]
    for k in n.kids:
        walk(k, decls, found)


if __name__ == "__main__":
    units = [c for c in json.load(open(WT / "build-port/compile_commands.json"))
             if c["file"].replace("\\", "/").lower().startswith(SRC)]
    if len(sys.argv) > 1 and not ONE:
        units = [c for c in units if sys.argv[1] in c["file"]]
    found, bad = {}, []
    with multiprocessing.Pool(4) as pool:
        for c, (rc, f) in zip(units, pool.imap(unit, units)):
            found.update(f)
            if rc:
                bad.append(c["file"])
    print(f"{len(units)} units, {len(bad)} failed {bad[:3]}, {len(found)} sites")
    for (file, line, how), eff in sorted(found.items()):
        print(f"{file[len(SRC) + 1:]}:{line} {how}: " + " | ".join(",".join(e) for e in eff))
