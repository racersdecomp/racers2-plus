#!/usr/bin/env python3
"""The native Linux build (LINUX.md): x86_64, SDL's GPU backend on Vulkan, for a PC and the Steam Deck.

  python3 tools/linux.py build [ninja args]    SDL3 (once), then build-linux/LEGORacers2
  python3 tools/linux.py test                  the platform layer's test (needs a display: Xvfb will do)
  python3 tools/linux.py package               build-linux/lr2-plus-linux/ and lr2-plus-linux.tar.gz: the program, its start script and a
                                               README, for a player's own game files
  python3 tools/linux.py symbolize FILE        the functions of a crash in a player's lr2.log (same build)

Compared with the Windows build, frame by frame: tools/port_replay.py --sides x86,linux (LINUX.md).
The toolchain: python3 -I tools/fetch_portable_toolchain.py --linux
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc
import netplay_build
import online
import port

TOOLS = tc.DEST
BUILD = ROOT / "build-linux"
EXE = BUILD / "LEGORacers2"
SYSROOT = TOOLS / "steamrt-sniper"

# As tools/port.py's list, for this system's drivers: video X11 and Wayland, audio PipeWire, PulseAudio and ALSA. What is
# ON must be found (the libraries themselves are loaded when the program runs, and may be missing there).
SDL_OFF = ("RENDER CAMERA POWER SENSOR DIALOG TRAY OPENGL OPENGLES OFFSCREEN DUMMYVIDEO KMSDRM JACK SNDIO FRIBIDI LIBTHAI "
           "LIBURING X11_XTEST SHARED TEST_LIBRARY TESTS EXAMPLES").split()
SDL_NEEDED = ("SDL_VIDEO_DRIVER_X11", "SDL_VIDEO_DRIVER_WAYLAND", "SDL_AUDIO_DRIVER_PIPEWIRE", "SDL_AUDIO_DRIVER_PULSEAUDIO",
              "SDL_AUDIO_DRIVER_ALSA", "HAVE_LIBUDEV_H", "SDL_JOYSTICK_HIDAPI", "SDL_VIDEO_VULKAN", "SDL_GPU_VULKAN",
              "HAVE_LIBDECOR_H", "HAVE_DBUS_DBUS_H")


def run(args, what):
    env = dict(os.environ, PKG_CONFIG_SYSROOT_DIR=str(SYSROOT), PKG_CONFIG_PATH="",
               PKG_CONFIG_LIBDIR=f"{SYSROOT}/usr/lib/x86_64-linux-gnu/pkgconfig:{SYSROOT}/usr/share/pkgconfig")
    p = subprocess.run([str(a) for a in args], env=env, capture_output=True, text=True, errors="replace")
    if p.returncode:
        lines = [l for l in p.stdout.splitlines() if not l.startswith("[")]
        print("\n".join(lines[-120:]) + p.stderr[-3000:])
        port.die(f"{what} failed (exit {p.returncode})")
    return p.stdout


def sysroot_program(name, directory):
    """A script that runs the sysroot's program `name` with the sysroot's own loader and libraries."""
    script = directory / name
    directory.mkdir(parents=True, exist_ok=True)
    script.write_text(f'''#!/bin/sh
exec "{SYSROOT}/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2" --library-path \\
  "{SYSROOT}/lib/x86_64-linux-gnu:{SYSROOT}/usr/lib/x86_64-linux-gnu" "{SYSROOT}/usr/bin/{name}" "$@"
''')
    script.chmod(0o755)
    return script


def configure(src, out, *defs):
    return run(["cmake", "-S", src, "-B", out, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={ROOT / 'port/linux/toolchain.cmake'}",
                f"-DLLVM_MINGW={TOOLS / 'llvm-mingw'}", f"-DSYSROOT={SYSROOT}", *defs], "cmake")


def sdl():
    """The static SDL3 for these options, built once. -> its install directory"""
    defs = ["-DCMAKE_BUILD_TYPE=Release", "-DSDL_STATIC=ON", "-DSDL_INSTALL=ON", f"-DSDL_REVISION={tc.SDL_COMMIT}",
            *[f"-DSDL_{o}=OFF" for o in SDL_OFF]]
    key = hashlib.sha1(" ".join([tc.TOOLS[tc.SDL][1], tc.TOOLS["llvm-mingw"][1], tc.LINUX_TOOLS["steamrt-sniper"][1],
                                 (ROOT / "port/linux/toolchain.cmake").read_text(), *defs]).encode()).hexdigest()[:10]
    out = TOOLS / f"sdl3-linux-{key}"
    if out.exists():
        return out
    print("building SDL3 (once) ...", flush=True)
    tmp = TOOLS / f".sdl3-linux-{key}-{os.getpid()}"
    configure(TOOLS / tc.SDL, tmp / "build", *defs, f"-DCMAKE_INSTALL_PREFIX={tmp / 'out'}",
              f"-DWAYLAND_SCANNER={sysroot_program('wayland-scanner', tmp)}",
              f"-DPKG_CONFIG_EXECUTABLE={sysroot_program('pkg-config', tmp)}")
    text = "".join(p.read_text() for p in (tmp / "build").glob("include-config-*/build_config/SDL_build_config.h"))
    missing = [n for n in SDL_NEEDED if f"#define {n} 1" not in text]
    if missing:
        port.die(f"SDL3 was configured without {', '.join(missing)}: see {tmp}")
    run(["ninja", "-C", tmp / "build", *port.jobs(), "install"], "building SDL3")
    try:
        (tmp / "out").rename(out)  # whole or not at all
    except OSError:
        if not out.exists():
            raise
    shutil.rmtree(tmp, ignore_errors=True)
    return out


def build(args=()):
    missing = [n for n in ["llvm-mingw", tc.SDL, *tc.LINUX_TOOLS] if not tc.installed(n)]
    if missing:
        port.die(f"toolchain incomplete ({', '.join(missing)}): python3 -I tools/fetch_portable_toolchain.py --linux")
    lib = sdl()
    cache = BUILD / "CMakeCache.txt"
    if not (BUILD / "build.ninja").exists() or not cache.exists() or str(lib) not in cache.read_text(errors="replace"):
        cache.unlink(missing_ok=True)
        configure(ROOT / "port", BUILD, f"-DSDL3_LIB={lib}")
    netplay_build.write_header(BUILD)
    run(["ninja", "-C", BUILD, *port.jobs(args), *args], "the build")
    wrong = netplay_build.write_ranges(BUILD, BUILD / "LEGORacers2.map")
    if wrong:
        port.die(wrong)
    online.build(BUILD, configure, lambda out: run(["ninja", "-C", out, *port.jobs(), "lr2online"], "building the online library"))


def test():
    out = BUILD / "platformtest"
    out.mkdir(exist_ok=True)
    try:
        p = subprocess.Popen([str(BUILD / "lr2platformtest")], cwd=out, env=dict(os.environ, SDL_AUDIO_DRIVER="dummy"))
        return p.wait(timeout=60)
    except subprocess.TimeoutExpired:
        p.kill()  # SDL takes the milder signals for the user closing the window
        port.die("the platform test hangs")


def glibc_needed(exe):
    """The newest glibc version the program asks for."""
    out = subprocess.run([port.native("llvm-mingw/bin/llvm-readobj"), "--dyn-syms", str(exe)], capture_output=True, text=True).stdout
    return max((tuple(map(int, v.split("."))) for v in re.findall(r"@GLIBC_([\d.]+)", out)), default=(0,))


def package():
    build()
    out = BUILD / "lr2-plus-linux"
    shutil.rmtree(out, ignore_errors=True)
    (out / "licenses").mkdir(parents=True)
    run([TOOLS / "llvm-mingw/bin/llvm-strip", "-o", out / "LEGORacers2", EXE], "strip")
    import online
    if online.available():  # play by room code
        run([TOOLS / "llvm-mingw/bin/llvm-strip", "--strip-unneeded", "-o", out / "liblr2online.so", BUILD / "liblr2online.so"], "strip")
        shutil.copy2(BUILD / "cacert.pem", out)
        online.add_licenses(out / "licenses")
    needs = max(glibc_needed(out / n) for n in ("LEGORacers2", "liblr2online.so") if (out / n).exists())
    if not (2, 0) < needs <= (2, 31):
        port.die(f"the program asks for glibc {needs}: more than the Steam Runtime's 2.31")
    shutil.copy2(BUILD / "netplay_ranges.txt", out)  # stripping moves nothing
    shutil.copy2(ROOT / "port/linux/lr2.sh", out)
    shutil.copy2(ROOT / "port/linux/launcher.sh", out)
    shutil.copy2(ROOT / "port/linux/README.txt", out)
    commit = subprocess.run(["git", "-C", str(ROOT), "describe", "--always", "--dirty"], capture_output=True, text=True)
    (out / "VERSION").write_text(f"LEGO Racers 2 for Linux, {commit.stdout.strip()}\n")
    third = ROOT / "third_party"
    for name, source in (("LGPL-3.0.txt", ROOT / "LICENSE"), ("GPL-3.0.txt", ROOT / "COPYING"),
                         ("SDL3.txt", TOOLS / tc.SDL / "LICENSE.txt"), ("core-math.txt", third / "core-math/LICENSE"),
                         ("ogg.txt", third / "xiph/ogg/COPYING"), ("vorbis.txt", third / "xiph/vorbis/COPYING"),
                         ("pl_mpeg.md", third / "pl_mpeg/README.md")):
        shutil.copyfile(source, out / "licenses" / name)
    archive = BUILD / "lr2-plus-linux.tar.gz"

    def plain(m):  # no account names of the machine it was made on
        m.uid = m.gid = 0
        m.uname = m.gname = ""
        return m
    with tarfile.open(archive, "w:gz") as t:
        t.add(out, "lr2-plus-linux", filter=plain)
    print(f"{out}\n{archive} ({archive.stat().st_size / 1e6:.1f} MB), needs glibc {'.'.join(map(str, needs))}")


def symbolize(file):
    """Lines like "...LEGORacers2(+0x1234) [0x...]" of the crash log."""
    addrs = re.findall(r"LEGORacers2\(\+(0x[0-9a-f]+)\)", Path(file).read_text(errors="replace"))
    if not addrs:
        port.die(f"no crash in {file}")
    subprocess.run([port.native("llvm-mingw/bin/llvm-symbolizer"), f"--obj={EXE}", "--demangle", "--basenames", "--inlines",
                    "--pretty-print", *addrs])


def main():
    if not sys.platform.startswith("linux"):
        port.die("this build is made on Linux")
    if sys.argv[1:2] == ["build"]:
        build(sys.argv[2:])
        return 0
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=["build", "test", "package", "symbolize"])
    p.add_argument("file", nargs="?")
    a = p.parse_args()
    if a.command == "symbolize":
        return symbolize(a.file or p.error("which log?"))
    return {"test": test, "package": package}[a.command]()


if __name__ == "__main__":
    sys.exit(main())
