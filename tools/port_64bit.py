"""What stands between the portable build and a 64-bit one, measured with the compiler: every game unit syntax-checked for
x86_64 (no link, nothing built), and every record laid out for i686 and for x86_64.

  python tools/port_64bit.py [-j N] [--records]     needs a configured build-port/ (tools/port.py build)

Prints the errors and pointer/integer casts by file, then the records whose layout changes (--records: each with its size).
A changed record is a bug only if something depends on its size or offsets: a file, or code that writes them as numbers."""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys

from port_layout import ROOT, records

WARN = ["-Wno-everything", "-Wpointer-to-int-cast", "-Wint-to-pointer-cast", "-Wvoid-pointer-to-int-cast",
        "-Wint-to-void-pointer-cast", "-Wmicrosoft-cast", "-Wshorten-64-to-32"]
DIAG = re.compile(r"^(.*?):(\d+):(\d+): (error|warning): (.*?)(?: \[(-W[\w-]+)[^\]]*\])?$")


def run(entry, x64):
    cmd = shlex.split(entry["command"].replace("\\", "/"))
    i = cmd.index("-o")
    cmd = [a for a in cmd[:i] + cmd[i + 2:] if a not in ("-c", "-w")]
    if x64:
        cmd = [a for a in cmd if not a.startswith(("-march=", "-mfpmath="))] + ["--target=x86_64-w64-mingw32"]
    cmd += ["-fsyntax-only", "-ferror-limit=0", "-Xclang", "-fdump-record-layouts-complete"] + WARN
    p = subprocess.run(cmd, cwd=entry["directory"], capture_output=True, text=True, errors="replace")
    return records(p.stdout), p.stderr


def rel(path):
    path = path.replace("\\", "/")
    root = ROOT.as_posix() + "/"
    return path[len(root):] if path.lower().startswith(root.lower()) else path


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 4) // 2))
    ap.add_argument("--records", action="store_true")
    a = ap.parse_args()
    db = json.loads((ROOT / "build-port" / "compile_commands.json").read_text())
    db = [e for e in db if rel(e["file"]).startswith(("src/", "gfx/", "platform/"))]
    diags, seen, changed = set(), set(), {}
    own = set()  # the records the sources declare (the dump also lists the system's and SDL's)
    for f in (ROOT / "src").rglob("*"):
        if f.suffix.lower() in (".c", ".cpp", ".h"):
            own.update(re.findall(r"\b(?:class|struct|union)\s+(\w+)[^;{()]*\{", f.read_text(encoding="latin-1")))

    def one(e):
        return run(e, False), run(e, True)

    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        for (r32, _), (r64, err) in ex.map(one, db):
            for line in err.splitlines():
                m = DIAG.match(line)
                if m:
                    diags.add((rel(m[1]), int(m[2]), int(m[3]), m[4], m[6] or "", m[5]))
            for n in r32.keys() & r64.keys() - seen:
                if re.sub(r"^(class|struct|union) ", "", n).split("<")[0].split("::")[-1] not in own:
                    continue
                seen.add(n)
                if r32[n] != r64[n]:
                    changed[n] = (r32[n][0], r64[n][0])
    for kind in ("error", "warning"):
        by_file = collections.Counter(d[0] for d in diags if d[3] == kind)
        print(f"{kind}s: {sum(by_file.values())} places in {len(by_file)} files")
        for f, n in by_file.most_common():
            print(f"  {n:4}  {f}")
    print("by message:")
    msgs = collections.Counter((d[3], d[4] or re.sub(r"'[^']*'", "'..'", d[5])) for d in diags)
    for (kind, m), n in msgs.most_common(20):
        print(f"  {n:4}  {kind}: {m}")
    print(f"records of src/: {len(seen)} compared, {len(changed)} change size or offsets on x86_64")
    if a.records:
        for n, (s32, s64) in sorted(changed.items()):
            print(f"  {n}: {s32} -> {s64}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
