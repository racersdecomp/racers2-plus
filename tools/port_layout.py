"""Class layout check of the portable build: every record of every game unit laid out with the Visual C++ ABI and with ours
(Itanium C++ ABI, as on Linux / macOS), and the differences: size, member offsets, vtable pointer.

  python tools/port_layout.py [-j N]        needs a configured build-port/ (tools/port.py build)

Game code reads structs from files, casts between classes and writes sizes as numbers, so a difference is a likely bug."""
import argparse
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INC = (ROOT / "toolchain" / "llvm-mingw" / "include").as_posix()
# The Visual C++ target, still reading mingw-w64's headers.
MS = ["--target=i686-pc-windows-msvc", "-fno-ms-compatibility", "-fgnuc-version=4.2.1", "-D__MINGW32__", "-D_WIN32", "-D_X86_", "-D__i386__", "-Dconstexpr=", "-D_LIBCPP_NO_VCRUNTIME",
      "-isystem", INC + "/c++/v1", "-isystem", INC]
LINE = re.compile(r"^\s*(\d+)(?::[\d-]+)? \|(\s+)(.*)$")


def records(text):
    out = {}
    for block in text.split("*** Dumping AST Record Layout")[1:]:
        name, rows, size = None, [], None
        for l in block.splitlines():
            m = LINE.match(l)
            if m:
                what = m.group(3)
                if name is None:
                    name = what.replace(" (empty)", "")
                    continue
                if len(m.group(2)) == 3:  # direct bases and members only: nested records have their own dump
                    what = re.sub(r"^\(.* vf(?:table|ptr) pointer\)$|^\(.* vtable pointer\)$", "vptr", what)
                    what = re.sub(r" \(primary base\)|\(primary base\)|\(base\)|\(empty\)", "", what)
                    rows.append((int(m.group(1)), re.sub(r"\(unnamed[^)]*\)|\(anonymous[^)]*\)", "(anon)", what).strip()))
            elif "sizeof=" in l and size is None:
                size = int(re.search(r"sizeof=(\d+)", l).group(1))
        if name and "/include/" not in name:
            out[name] = (size, tuple(sorted(rows)))
    return out


def dump(entry, extra):
    cmd = [a for a in shlex.split(entry["command"].replace("\\", "/"))]
    i = cmd.index("-o")
    cmd = cmd[:i] + cmd[i + 2:]
    cmd = [a for a in cmd if a != "-c"] + ["-fsyntax-only", "-Xclang", "-fdump-record-layouts-complete"] + extra
    p = subprocess.run(cmd, cwd=entry["directory"], capture_output=True, text=True, errors="replace")
    return records(p.stdout), p.returncode, p.stderr


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 4) // 2))
    ap.add_argument("--only", help="only units whose path contains this")
    a = ap.parse_args()
    db = json.loads((ROOT / "build-port" / "compile_commands.json").read_text())
    db = [e for e in db if "/src/Game Code/" in e["file"].replace("\\", "/") or "/src/Engine/" in e["file"].replace("\\", "/")]
    if a.only:
        db = [e for e in db if a.only in e["file"]]
    seen, bad, failed = set(), 0, 0

    def one(e):
        return e, dump(e, MS), dump(e, [])

    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        for e, (ms, rc1, err1), (it, rc2, err2) in ex.map(one, db):
            if rc1 or rc2:
                failed += 1
                print(f"{e['file']}: the dump failed: {[l for l in (err1 + err2).splitlines() if "error:" in l][:4]}")
            for n in sorted(ms.keys() & it.keys() - seen):
                seen.add(n)
                if ms[n] == it[n]:
                    continue
                bad += 1
                print(f"{n}: size {ms[n][0]} -> {it[n][0]}")
                for o, w in sorted(set(ms[n][1]) - set(it[n][1])):
                    print(f"    VC++  {o:#x} {w}")
                for o, w in sorted(set(it[n][1]) - set(ms[n][1])):
                    print(f"    ours  {o:#x} {w}")
    print(f"{len(seen)} records compared, {bad} differ, {failed} units failed")
    return 1 if bad or failed else 0


if __name__ == "__main__":
    sys.exit(main())
