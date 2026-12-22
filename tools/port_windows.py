"""What of Windows the game and engine code (src/) still uses: headers, types and calls, counted by file.

  python tools/port_windows.py [--files]     needs a built build-port/ (tools/port.py build)

Calls come from the object files: the symbols they import (stdcall names, and Microsoft's C runtime names). Headers and
types are counted in the source text, comments left out. COM methods (Direct3D, DirectSound, DirectPlay) are calls through
a vtable and do not show as imports; their interface types are counted."""
import argparse
import collections
import re
import subprocess
import sys

from port_layout import ROOT

HEADERS = re.compile(r"#\s*include\s*<(windows|windowsx|mmsystem|mmreg|objbase|shfolder|shlobj|dsound|d3d8|d3dx8\w*|dplay8|"
                     r"dplobby8|dinput|winsock2?|io|direct|process|conio|tchar|new)\.h>")
TYPES = re.compile(r"\b(DWORD|WORD|BYTE|BOOL|UINT|LONG|ULONG|HRESULT|HANDLE|HWND|HINSTANCE|HMODULE|HDC|HKEY|HICON|LPSTR|"
                   r"LPCSTR|LPVOID|LPDWORD|WCHAR|LPWSTR|LPCWSTR|WPARAM|LPARAM|LRESULT|GUID|RECT|POINT|LARGE_INTEGER|"
                   r"CRITICAL_SECTION|WAVEFORMATEX|DSBUFFERDESC|PALETTEENTRY|TRUE|FALSE|__int64|__stdcall|__cdecl|__fastcall|"
                   r"__declspec|IDirect\w+|IID_\w+|CLSID_\w+|DP[NL]\w+|DS[A-Z]\w+|D3D\w+|MMRESULT|MMCKINFO|HMMIO)\b")
CRT = re.compile(r"^_?_(stricmp|strnicmp|strupr|strlwr|itoa|ltoa|wtoi|wcsicmp|findfirst|findnext|findclose|mkdir|chdir|"
                 r"getcwd|beginthreadex|endthreadex|splitpath|makepath|snprintf|vsnprintf|filelength|access|strdup)$")
COMMENT = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', re.S)


def rel(path):
    return path.relative_to(ROOT).as_posix()


def area(name):
    return "Engine/Direct3D" if name.startswith("src/Engine/Direct3D/") else "rest of src/"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--files", action="store_true")
    a = ap.parse_args()
    headers, types, typefiles, calls = collections.defaultdict(list), collections.Counter(), collections.Counter(), collections.defaultdict(set)
    for p in sorted((ROOT / "src").rglob("*")):
        if p.suffix.lower() not in (".c", ".cpp", ".h") or p.name == "stubs_auto.cpp":
            continue
        text = p.read_text(encoding="latin-1")
        for h in HEADERS.findall(text):
            headers[h].append(rel(p))
        found = TYPES.findall(COMMENT.sub(" ", text))
        types.update(found)
        if found:
            typefiles[rel(p)] = len(found)
    nm = str(ROOT / "toolchain/llvm-mingw/bin/llvm-nm.exe")
    if not (ROOT / "toolchain").exists():
        import fetch_portable_toolchain as tc
        nm = str(tc.DEST / "llvm-mingw/bin/llvm-nm.exe")
    mine = f"/{ROOT.name}/src/"  # CMake names a unit's object by the source's full path, spaces as underscores
    for o in (ROOT / "build-port/CMakeFiles/lr2.dir").rglob("*.obj"):
        if mine not in o.as_posix():
            continue
        src = "src/" + o.as_posix().split(mine)[1][:-4].replace("_", " ")
        out = subprocess.run([nm, "-u", str(o)], capture_output=True, text=True).stdout
        for line in out.split("\n"):
            s = line.split()[-1] if line.split() else ""
            s = s.removeprefix("__imp_")
            m = re.match(r"_([A-Za-z]\w*)@\d+$", s)
            if m:
                calls[m[1]].add(src)
            elif CRT.match(s):
                calls[s.lstrip("_")].add(src)
    print("headers (includes):")
    for h, fs in sorted(headers.items(), key=lambda x: -len(x[1])):
        print(f"  <{h}.h>  {len(fs)}" + (": " + ", ".join(fs) if a.files or len(fs) < 4 else ""))
    for where in ("rest of src/", "Engine/Direct3D"):
        fs = {f: n for f, n in typefiles.items() if area(f) == where}
        print(f"Windows / Direct* type names, {where}: {sum(fs.values())} uses in {len(fs)} files")
        for f, n in sorted(fs.items(), key=lambda x: -x[1])[:None if a.files else 12]:
            print(f"  {n:5}  {f}")
    print("type names, all of src/:", ", ".join(f"{t} {n}" for t, n in types.most_common(30)))
    byfile = collections.defaultdict(list)
    for c, fs in calls.items():
        for f in fs:
            byfile[f].append(c)
    print(f"imported calls: {len(calls)} functions from {len(byfile)} units")
    for f, cs in sorted(byfile.items()):
        print(f"  {f}: {', '.join(sorted(cs))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
