#!/usr/bin/env python3
"""Install the portable build's toolchain (llvm-mingw, CMake, Ninja) and the SDL3 source under toolchain/ (git-ignored) in the main
checkout; its git worktrees use the same copy.

  python -I tools/fetch_portable_toolchain.py            download what is missing, print the environment to use
  python -I tools/fetch_portable_toolchain.py --check    only report what is installed (exit 1 if anything is missing)

Pinned releases, each checked against its SHA-256 before it is unpacked; a mismatch installs nothing. Archives are only
unpacked (Python's zipfile, each into its own new directory), never executed. Nothing is installed system-wide.
"""
import argparse
import concurrent.futures
import hashlib
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main_checkout():
    """The main checkout of this repository: its git worktrees share one toolchain/ and one build-ref/."""
    p = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                       capture_output=True, text=True)
    d = Path(p.stdout.strip()).parent if p.returncode == 0 else ROOT
    return d if (d / "tools").is_dir() else ROOT


DEST = main_checkout() / "toolchain"
GH = "https://github.com/"
# SDL3 is pinned to a development commit (PLAN.md "Graphics decisions": until a release has the web GPU backend). Each pin
# has its own directory, so worktrees that are still on an older one keep theirs.
SDL_COMMIT = "5bd067cf1f16f27db721d142d2fbb6fbcde85c78"
SDL = "sdl3-" + SDL_COMMIT[:7]
# name: (url, sha256, directory to add to PATH, below toolchain/<name>/, or None)
TOOLS = {
    "llvm-mingw": (
        GH + "mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip",
        "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797", "bin"),
    "cmake": (
        GH + "Kitware/CMake/releases/download/v4.4.6/cmake-4.4.6-windows-x86_64.zip",
        "fb1f767933b9a3c4676599457844abbd8e02c2ad5d363adb60883257836d9938", "bin"),
    "ninja": (
        GH + "ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
        "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65", ""),
    # Source, not the prebuilt libraries: tools/port.py builds the few parts the game uses, linked statically.
    SDL: (
        GH + f"libsdl-org/SDL/archive/{SDL_COMMIT}.zip",
        "770b7eba58973291e7c790a0a20acc87612d85641289e5f25aa9ceddb242113b", None),
}


def installed(name):
    stamp = DEST / name / ".sha256"
    return stamp.exists() and stamp.read_text().strip() == TOOLS[name][1]


def install(name):
    url, sha, _ = TOOLS[name]
    tmp = DEST / f".{name}.tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    zpath = tmp / "download.zip"
    h = hashlib.sha256()
    req = urllib.request.Request(url, headers={"User-Agent": "fetch-toolchain"})
    with urllib.request.urlopen(req, timeout=60) as r, open(zpath, "wb") as f:
        while chunk := r.read(1 << 20):
            h.update(chunk)
            f.write(chunk)
    if h.hexdigest() != sha:
        shutil.rmtree(tmp)
        raise RuntimeError(f"{name}: SHA-256 is {h.hexdigest()}, expected {sha}")
    out = tmp / "x"
    with zipfile.ZipFile(zpath) as z:
        for n in z.namelist():
            if not (out / n).resolve().is_relative_to(out.resolve()):
                raise RuntimeError(f"{name}: unsafe path in archive: {n}")
        z.extractall(out)
    top = list(out.iterdir())
    root = top[0] if len(top) == 1 and top[0].is_dir() else out  # drop the archive's single top directory
    (root / ".sha256").write_text(sha + "\n")
    shutil.rmtree(DEST / name, ignore_errors=True)
    shutil.move(str(root), str(DEST / name))
    shutil.rmtree(tmp)
    return f"{name}: installed"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    missing = [n for n in TOOLS if not installed(n)]
    if a.check:
        for n in TOOLS:
            print(f"{n}: {'missing' if n in missing else 'ok'}")
        return 1 if missing else 0
    rc = 0
    with concurrent.futures.ThreadPoolExecutor() as ex:
        for f in [ex.submit(install, n) for n in missing]:
            try:
                print(f.result())
            except Exception as e:
                print(f"FAILED {e}", file=sys.stderr)
                rc = 1
    if rc:
        return rc
    dirs = [(DEST / n / sub) for n, (_, _, sub) in TOOLS.items() if sub is not None]
    print("\nPowerShell:  $env:PATH = \"" + ";".join(str(d) for d in dirs) + ";$env:PATH\"")
    print("bash:        export PATH=\"" + ":".join("$(cygpath -u '%s')" % d for d in dirs) + ":$PATH\"")
    print("(tools/port.py finds toolchain/ by itself; PATH is only needed for running cmake or ninja by hand)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
