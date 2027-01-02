#!/usr/bin/env python3
"""Install the portable build's toolchain (llvm-mingw, CMake, Ninja) and the SDL3 source under toolchain/ (git-ignored) in the main
checkout; its git worktrees use the same copy.

  python -I tools/fetch_portable_toolchain.py            download what is missing, print the environment to use
  python -I tools/fetch_portable_toolchain.py --check    only report what is installed (exit 1 if anything is missing)
  python -I tools/fetch_portable_toolchain.py --shaders  also the shader compilers. Only needed to change a shader: the
                                                         compiled blobs are committed (tools/build_shaders.py)
  python -I tools/fetch_portable_toolchain.py --web      also Emscripten and Node, for the browser build (tools/web.py);
                                                         on Linux a pinned Chrome too
  python -I tools/fetch_portable_toolchain.py --online   also libdatachannel and Mbed TLS (source) and root certificates, for
                                                         play by room code (tools/online.py)
  python -I tools/fetch_portable_toolchain.py --rooms    also workerd, to run the room service on this computer for tests
                                                         (tools/rooms.py; Linux hosts)
  python -I tools/fetch_portable_toolchain.py --linux    also the Steam Runtime's headers and libraries (1.2 GB, about 1 GB
                                                         kept), for the native Linux build (tools/linux.py; Linux hosts)

Pinned releases, each checked against its SHA-256 before it is unpacked; a mismatch installs nothing. Archives are only
unpacked (Python's zipfile and tarfile, each into its own new directory), never executed. Nothing is installed system-wide. On Linux (x86_64 host) only
llvm-mingw and SDL3 are fetched without --web or --linux; cmake and ninja are the system's.
"""
import argparse
import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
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


# LR2_TOOLCHAIN: another place for it, such as a build machine's cache, which outlives the checkout (scripts/ci.sh).
DEST = Path(os.environ.get("LR2_TOOLCHAIN") or main_checkout() / "toolchain")
GH = "https://github.com/"
# SDL3 is pinned to a development commit (PORTING.md "The platform layer": until a release has the web GPU backend). Each pin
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

# Linux cross-builds the Windows exe: the same llvm-mingw release for a Linux host, and the system's cmake and ninja.
if sys.platform.startswith("linux"):
    TOOLS = {
        "llvm-mingw": (
            GH + "mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64.tar.xz",
            "7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be", "bin"),
        SDL: TOOLS[SDL],
    }


# The shader compilers (PORTING.md "Graphics"): HLSL to DXIL and SPIR-V (DXC), SPIR-V to WGSL (Tint) and to MSL (shadercross).
# shadercross is a CI artifact of libsdl-org/SDL_shadercross (commit 8b02e477): GitHub hands those only to a signed-in
# user, so it is fetched with `gh`, and it expires 2027-03-18.
SHADER_TOOLS = {
    "dxc": (GH + "microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/dxc_2026_11_26.zip",
            "c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113", None),
    "tint": (GH + "google/dawn/releases/download/v20261218.113410/"
             "Dawn-3ccc7b5f11c6c27abf73da9740ee0e2210f41c84-windows-latest-Release.tar.gz",
             "9207c1c0796154f4167b458e0a94b90b68648f9e2cac5f2845f0098335e656ab", None),
    "shadercross": ("gh:repos/libsdl-org/SDL_shadercross/actions/artifacts/17246896311/zip",
                    "182a485af5ff5cf36b770783a672a4ecb91f7a405f02401282493130cb665933", None),
}


# The browser build (tools/web.py): the two archives emsdk 7.0.5 installs, from its download server (release
# 0c579737e35d4ae5609d3984dbda51ac113f7dff), without emsdk itself; the system's Python runs Emscripten. On the first
# build Emscripten fetches one more: google/dawn's emdawnwebgpu package v20261105.214757, whose SHA-512 is pinned in its
# tools/ports/emdawnwebgpu.py.
EMS = "https://storage.googleapis.com/webassembly/emscripten-releases-builds/"
WEB_TOOLS = {
    "emscripten": (EMS + "win/0c579737e35d4ae5609d3984dbda51ac113f7dff/wasm-binaries.zip",
                   "cbd45c9ab1c1aed470d654d9c339c3e57f5e6190773f1a151c301225b6affe73", None),
    "node": (EMS + "deps/node-v24.19.0-win-x64.zip",
             "57f71ab3652e797d84acddc79c81cc9ff1c6ddb2a1974cdb83f00fee9bff4c73", None),
}

# The same release for a Linux host, and Google's Chrome for Testing to run the build headless (on Windows the installed
# Chrome or Edge does). Node's hash is the one nodejs.org publishes.
if sys.platform.startswith("linux"):
    WEB_TOOLS = {
        "emscripten": (EMS + "linux/0c579737e35d4ae5609d3984dbda51ac113f7dff/wasm-binaries.tar.xz",
                       "7f9040402eddaa48a673ba1d4268a83b3271222fe6534d7d579f8607e715ebd0", None),
        "node": (EMS + "deps/node-v24.19.0-linux-x64.tar.xz",
                 "14b342e71204f811bde6153be8e04b62aef63c236fef92b55f9c83154b409647", None),
        "chrome": ("https://storage.googleapis.com/chrome-for-testing-public/159.0.8154.112/linux64/chrome-linux64.zip",
                   "6b10f4a9d82f26bff4c2ad4884f3ff955245de7cd8c9ec0745eee485fdd2f4eb", None),
    }

# The native Linux build (tools/linux.py): headers and libraries of Valve's Steam Runtime 3 "sniper" (Debian 11, glibc 2.31),
# so that the program also starts on a system older than the one it was built on. The compiler is llvm-mingw's clang.
LINUX_TOOLS = {
    "steamrt-sniper": (
        "https://repo.steampowered.com/steamrt-images-sniper/snapshots/3.0.20261110.268881/"
        "com.valvesoftware.SteamRuntime.Sdk-amd64,i386-sniper-sysroot.tar.gz",
        "89e18e0b0605609b1313e3177ae90a4cac04bb765a13ddc1692c8da5c2898ef1", None),
}
# Play by room code (tools/online.py). libdatachannel's submodules are archives of their own, at the commits it names.
LDC_COMMIT = "af4d275e6a61ba3da7ed83dec8d2edb63f51a2bc"  # v0.25.0
JUICE_COMMIT = "9924b454794e00237192c799b7d07d9c7b00af2e"
USRSCTP_COMMIT = "6a768c4618ca2442cfda21064075f84ff94c1863"
PLOG_COMMIT = "94899e0b926ac1b0f4750bfbd495167b4a6ae9ef"
LDC, JUICE, USRSCTP, PLOG = (n + "-" + c[:7] for n, c in (("libdatachannel", LDC_COMMIT), ("libjuice", JUICE_COMMIT),
                                                         ("usrsctp", USRSCTP_COMMIT), ("plog", PLOG_COMMIT)))
MBEDTLS, ROOTS = "mbedtls-3.6.8", "cacert-2026-12-03"
ONLINE_TOOLS = {
    LDC: (GH + f"paullouisageneau/libdatachannel/archive/{LDC_COMMIT}.zip",
          "f6ab6b3381d9c3076113f842a4896c7dd18645192db0bd10139c1104c887c36f", None),
    JUICE: (GH + f"paullouisageneau/libjuice/archive/{JUICE_COMMIT}.zip",
            "6dff93fa65c43d31c1c52deb89498d83dcbec63c6587d18a129322914c133a37", None),
    USRSCTP: (GH + f"paullouisageneau/usrsctp/archive/{USRSCTP_COMMIT}.zip",
              "4da5b6aa85140b655f722c81c567b7a1fd646759f662d14f938b2eb9aeb43fae", None),
    PLOG: (GH + f"SergiusTheBest/plog/archive/{PLOG_COMMIT}.zip",
           "195415f664dccc6682c344ca0e1966674555f0be07e9552d4f760860acce719d", None),
    MBEDTLS: (GH + "Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2",
              "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b", None),
    ROOTS: ("https://curl.se/ca/cacert-2026-12-03.pem",
            "e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12", None),
}
# Cloudflare's own runtime for Workers, from the npm registry; the version wrangler 4.177.0 uses.
ROOMS_TOOLS = {
    "workerd": ("https://registry.npmjs.org/@cloudflare/workerd-linux-64/-/workerd-linux-64-1.20261217.1.tgz",
                "dc141e1b0548178d7e4fdd01839d7b5114650033dc60646cabb14593b644521f", None),
}
# What is kept of it: 64-bit headers and libraries, and two programs SDL's build runs.
SYSROOT_KEEP = re.compile(r"(lib64|lib/x86_64-linux-gnu|usr/include|usr/lib/x86_64-linux-gnu/([^/]+|pkgconfig/.*)|"
                          r"usr/lib/gcc/x86_64-linux-gnu|usr/share/(pkgconfig|wayland[^/]*)|usr/bin/(wayland-scanner|pkg-config))(/|$)")
SYSROOT_DROP = re.compile(r"usr/include/(i386-linux-gnu|llvm|boost|gtk|c\+\+/14)|/(32|x32)(/|$)")


def spec(name):
    return {**TOOLS, **SHADER_TOOLS, **WEB_TOOLS, **LINUX_TOOLS, **ONLINE_TOOLS, **ROOMS_TOOLS}[name]


def installed(name):
    stamp = DEST / name / ".sha256"
    return stamp.exists() and stamp.read_text().strip() == spec(name)[1]


def download(url, path):
    with open(path, "wb") as f:
        if url.startswith("gh:"):
            subprocess.run(["gh", "api", url[3:]], stdout=f, check=True)
            return
        req = urllib.request.Request(url, headers={"User-Agent": "fetch-toolchain"})
        with urllib.request.urlopen(req, timeout=60) as r:
            shutil.copyfileobj(r, f, 1 << 20)


def unpack(path, out):
    if tarfile.is_tarfile(path):
        with tarfile.open(path) as t:
            t.extractall(out, filter="data")  # refuses paths and links that leave `out`
        return
    if not zipfile.is_zipfile(path):  # one file, the certificates
        shutil.copyfile(path, out / "cacert.pem")
        return
    with zipfile.ZipFile(path) as z:
        for n in z.namelist():
            if not (out / n).resolve().is_relative_to(out.resolve()):
                raise RuntimeError(f"unsafe path in archive: {n}")
        z.extractall(out)
        if sys.platform != "win32":  # zipfile drops the modes: the programs could not be started
            for i in z.infolist():
                if (i.external_attr >> 16) & 0o111 and not i.is_dir():
                    f = out / i.filename
                    f.chmod(f.stat().st_mode | 0o111)


def unpack_sysroot(path, out):
    """The kept part; links to an absolute path (inside the sysroot) become relative."""
    def members(t):
        for m in t:
            m.name = m.name.removeprefix("./").rstrip("/")
            if m.isdir() or not SYSROOT_KEEP.match(m.name) or SYSROOT_DROP.search(m.name):
                continue
            if m.issym() and m.linkname.startswith("/"):
                m.linkname = "../" * m.name.count("/") + m.linkname.lstrip("/")
            yield m
    with tarfile.open(path, "r|gz") as t:
        t.extractall(out, members(t), filter="data")


def install(name):
    url, sha, _ = spec(name)
    tmp = DEST / f".{name}.tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    archive = tmp / "download"
    download(url, archive)
    with open(archive, "rb") as f:
        got = hashlib.file_digest(f, "sha256").hexdigest()
    if got != sha:
        shutil.rmtree(tmp)
        raise RuntimeError(f"{name}: SHA-256 is {got}, expected {sha}")
    out = tmp / "x"
    out.mkdir()
    (unpack_sysroot if name in LINUX_TOOLS else unpack)(archive, out)
    inner = list(out.glob("*.tar.gz"))
    if len(inner) == 1 and len(list(out.iterdir())) == 1:  # a CI artifact: a zip around the release archive
        out = tmp / "y"
        unpack(inner[0], out)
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
    p.add_argument("--shaders", action="store_true")
    p.add_argument("--web", action="store_true")
    p.add_argument("--linux", action="store_true")
    p.add_argument("--online", action="store_true")
    p.add_argument("--rooms", action="store_true")
    a = p.parse_args()
    wanted = [*TOOLS, *(SHADER_TOOLS if a.shaders else []), *(WEB_TOOLS if a.web else []),
              *(LINUX_TOOLS if a.linux else []), *(ONLINE_TOOLS if a.online else []), *(ROOMS_TOOLS if a.rooms else [])]
    missing = [n for n in wanted if not installed(n)]
    if a.check:
        for n in wanted:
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
    if sys.platform.startswith("linux"):
        return 0  # tools/port.py finds toolchain/ by itself
    print("\nPowerShell:  $env:PATH = \"" + ";".join(str(d) for d in dirs) + ";$env:PATH\"")
    print("bash:        export PATH=\"" + ":".join("$(cygpath -u '%s')" % d for d in dirs) + ":$PATH\"")
    print("(tools/port.py finds toolchain/ by itself; PATH is only needed for running cmake or ninja by hand)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
