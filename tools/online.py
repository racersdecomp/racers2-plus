"""Builds the library for play by room code (port/online/), beside the program: tools/port.py and tools/linux.py call this.

Its sources are pinned like the rest of the toolchain:  python3 -I tools/fetch_portable_toolchain.py --online
Without them the game is built all the same, and says that online play is not there."""
import hashlib
import os
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc

LDC, MBEDTLS, ROOTS = tc.LDC, tc.MBEDTLS, tc.ROOTS
DEPS = {"libjuice": tc.JUICE, "usrsctp": tc.USRSCTP, "plog": tc.PLOG}
# Changes to the pinned sources: (file below libdatachannel/, old, new). The licence (MPL-2.0) asks that they are offered as
# source: here they are, and the packages name them.
FIXES = [
    # with braces clang and the Steam Runtime's libstdc++ 10 take another constructor, which does not compile
    ("src/impl/utils.cpp", "return {seed.begin(), seed.end()};", "return std::seed_seq(seed.begin(), seed.end());"),
]
LICENSES = (("libdatachannel.txt", LDC, "LICENSE"), ("libjuice.txt", tc.JUICE, "LICENSE"), ("usrsctp.md", tc.USRSCTP, "LICENSE.md"),
            ("plog.txt", tc.PLOG, "LICENSE"), ("mbedtls.txt", MBEDTLS, "LICENSE"))
NOTICE = f"""Play by room code uses these libraries, all in one file (lr2online.dll or liblr2online.so):

libdatachannel   MPL-2.0      https://github.com/paullouisageneau/libdatachannel   commit {tc.LDC_COMMIT}
libjuice         MPL-2.0      https://github.com/paullouisageneau/libjuice         commit {tc.JUICE_COMMIT}
usrsctp          BSD-3-Clause https://github.com/paullouisageneau/usrsctp          commit {tc.USRSCTP_COMMIT}
plog             MIT          https://github.com/SergiusTheBest/plog               commit {tc.PLOG_COMMIT}
Mbed TLS         Apache-2.0 or GPL-2.0-or-later   https://github.com/Mbed-TLS/mbedtls   version {tc.MBEDTLS.removeprefix("mbedtls-")}
cacert.pem       MPL-2.0      Mozilla's root certificates, as https://curl.se/docs/caextract.html has them

Their source is at those addresses. Changed for this program:
""" + "".join(f"  libdatachannel {f}: `{old}` became `{new}`\n" for f, old, new in FIXES)


def available():
    return all(tc.installed(n) for n in tc.ONLINE_TOOLS)


def sources():
    """libdatachannel with its submodules and our changes, beside Mbed TLS: put together once. -> the directory"""
    key = hashlib.sha1(repr([[tc.ONLINE_TOOLS[n][1] for n in tc.ONLINE_TOOLS], FIXES]).encode()).hexdigest()[:10]
    out = tc.DEST / f"online-src-{key}"
    if out.exists():
        return out
    tmp = tc.DEST / f".online-src-{key}-{os.getpid()}"
    shutil.copytree(tc.DEST / LDC, tmp / "libdatachannel")
    shutil.copytree(tc.DEST / MBEDTLS, tmp / "mbedtls")
    for name, tool in DEPS.items():
        shutil.rmtree(tmp / "libdatachannel/deps" / name, ignore_errors=True)
        shutil.copytree(tc.DEST / tool, tmp / "libdatachannel/deps" / name)
    for name, old, new in FIXES:
        file = tmp / "libdatachannel" / name
        text = file.read_text()
        if text.count(old) != 1:
            raise RuntimeError(f"the change to {name} does not apply")
        file.write_text(text.replace(old, new))
    try:
        tmp.rename(out)  # whole or not at all
    except OSError:
        if not out.exists():
            raise
        shutil.rmtree(tmp)
    return out


def build(directory, configure, ninja):
    """configure(source, build directory, *defines) and ninja(build directory) are the caller's. Puts the library and the root
    certificates into `directory`. -> 0: without them, because the sources are not installed"""
    if not available():
        print("without online play: python3 -I tools/fetch_portable_toolchain.py --online", flush=True)
        return 0
    out, where = directory / "online", sources()
    if not (out / "build.ninja").exists() or where.as_posix() not in (out / "CMakeCache.txt").read_text(errors="replace"):
        shutil.rmtree(out, ignore_errors=True)
        configure(ROOT / "port/online", out, f"-DSOURCES={where.as_posix()}")
    ninja(out)
    for file in [*out.glob("lr2online.dll"), *out.glob("liblr2online.so"), tc.DEST / ROOTS / "cacert.pem"]:
        target = directory / file.name
        if not target.exists() or target.read_bytes() != file.read_bytes():
            target.unlink(missing_ok=True)
            shutil.copyfile(file, target)
    return 1


def add_licenses(directory):
    for name, tool, file in LICENSES:
        shutil.copyfile(tc.DEST / tool / file, directory / name)
    (directory / "online.txt").write_text(NOTICE)
