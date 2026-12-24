#!/usr/bin/env python3
"""The Windows package's updates (WINDOWS.md): the real starter, port/windows/start.cpp, under Wine, against a site on this computer.

  python3 tools/update_windows_test.py [NAME...]      every way it can go, with a small stand-in for the game; about a minute
  python3 tools/update_windows_test.py --real [--game DIR]   the package of tools/windows.py itself: a whole update, then a broken one, with the
                                                      game played (needs a display, Xvfb will do; DIR: default build-game)
  python3 tools/update_windows_test.py --site http://127.0.0.1:8788   as --real, but the package comes from a running "site.mjs local"

The starter knows no other address than https://goldenbrick.racing. So Windows' proxy setting names a proxy made here, which sends that name
to this computer, and a certificate made here is trusted. All of it runs in a network of its own that leads nowhere else: whatever goes wrong, the
real site is not asked. Everything lies in Wine prefixes of its own in build-windows/ and is removed.
"""
import argparse
import concurrent.futures
import hashlib
import io
import os
import queue
import random
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port
import windows
from update_test import A, B, C, D, Site, ident, wait_for

TOP = "lr2-plus-windows/"
WORKERS = 6
STARTER = STAND_IN = b""


def package(name, does="good", when=1000, kind="site"):
    """The files of a small package. A name is a version."""
    return {windows.STARTER: STARTER, "program/update.exe": STARTER, "program/LEGORacers2.exe": STAND_IN, "program/does": does.encode(),
            "program/VERSION": name.encode() + b"\n", "program/BUILD": f"{ident(name)} {when} {kind}\n".encode(),
            "program/licenses/noise.txt": random.Random(name).randbytes(300000)}


def zipped(files, how=zipfile.ZIP_DEFLATED):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", how) as z:
        for name, data in files.items():
            z.writestr(name if name.startswith("!") else TOP + name, data)
    return out.getvalue()


class WindowsSite(Site):
    def offer(self, files, archive=None, **change):
        data = archive or zipped(files)
        version, when, _ = files["program/BUILD"].decode().split()
        fields = {"lr2-plus-windows": 1, "version": version, "time": when, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "netplay": 0} | change
        self.files = {"/windows/latest.txt": "".join(f"{k} {v}\n" for k, v in fields.items()).encode(), f"/windows/lr2-plus-windows.{version}.zip": data}

    def loads(self):
        n = sum(p.endswith(".zip") for p, _ in self.asked)
        self.asked.clear()
        return n


class Proxy:
    """Windows' proxy: CONNECT goldenbrick.racing:443 goes to .site (None: nowhere); all else is refused and written down"""

    def __init__(self):
        self.site, self.others = None, []
        self.server = socket.create_server(("127.0.0.1", 0))
        self.port = self.server.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            c, _ = self.server.accept()
            threading.Thread(target=self.one, args=(c,), daemon=True).start()

    def one(self, c):
        head = b""
        try:
            while b"\r\n\r\n" not in head:
                more = c.recv(4096)
                if not more:
                    return
                head += more
            to = head.split()[1].decode()
            if to != "goldenbrick.racing:443" or not head.startswith(b"CONNECT "):
                self.others.append(to)
            if self.site is None or to != "goldenbrick.racing:443":
                c.sendall(b"HTTP/1.1 502 no\r\n\r\n")
                return
            s = socket.create_connection(("127.0.0.1", self.site.port))
            c.sendall(b"HTTP/1.1 200 yes\r\n\r\n")
            other = threading.Thread(target=self.pipe, args=(c, s), daemon=True)
            other.start()
            self.pipe(s, c)
            other.join()
            s.close()
        except OSError:
            pass
        finally:
            c.close()

    @staticmethod
    def pipe(a, b):
        try:
            while data := a.recv(65536):
                b.sendall(data)
        except OSError:
            pass
        for x in (a, b):
            try:
                x.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass


class Computer:
    """A Wine prefix with its proxy; one player at a time"""

    def __init__(self, prefix):
        self.prefix, self.proxy = prefix, Proxy()
        self.env = dict(os.environ, WINEPREFIX=str(prefix), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml,winedbg.exe=")
        if "DISPLAY" in os.environ and not REAL:
            del self.env["DISPLAY"]
        for f in prefix.glob("*.reg"):  # else it is the same file in all of them
            shutil.copyfile(f, prefix / "own")
            (prefix / "own").replace(f)
        name = b"127.0.0.1:%d" % self.proxy.port  # as Windows keeps it: a mark, a counter, "a proxy is set", its name's length, the name; no exceptions, no script
        self.wine("reg", "add", r"HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings\Connections", "/v", "DefaultConnectionSettings", "/t", "REG_BINARY",
                  "/d", (struct.pack("<4I", 0x46, 1, 3, len(name)) + name + bytes(40)).hex(), "/f")

    def wine(self, *args):
        p = subprocess.run(["wine", *args], env=self.env, capture_output=True, timeout=120)
        assert not p.returncode, (args, p.stdout, p.stderr)

    def off(self):
        """as a battery that is empty"""
        subprocess.run(["wineserver", "-k"], env=self.env, capture_output=True)
        subprocess.run(["wineserver", "-w"], env=self.env, capture_output=True, timeout=30)


REAL = False


def first_prefix(where, trusted):
    """A 64-bit prefix that trusts these certificates"""
    env = dict(os.environ, WINEPREFIX=str(where), WINEARCH="win64", WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")
    env.pop("DISPLAY", None)

    def wine(*args):
        p = subprocess.run(["wine", *args], env=env, capture_output=True, timeout=120)
        assert not p.returncode, (args, p.stdout, p.stderr)
    wine("wineboot", "-i")
    stand_in = where / "stand-in.exe"
    stand_in.write_bytes(STAND_IN)
    for der in trusted:
        wine(str(stand_in), "trust", port.win(der))
    subprocess.run(["wineserver", "-w"], env=env, timeout=60)


class Player:
    """An installed package and a site"""

    def __init__(self, tmp, computer, files=None, where="lr2 plus"):
        self.tmp, self.computer = Path(tempfile.mkdtemp(dir=tmp)), computer
        self.dir, self.log = self.tmp / where, self.tmp / "log"
        self.updates = self.dir / "updates"
        self.site = computer.proxy.site = WindowsSite(tmp)
        self.put(files or package("A"))
        (self.dir / "game").mkdir()
        (self.dir / "game/mine.txt").write_text("the player's")

    def put(self, files):
        """by hand, as the first time"""
        for name, data in files.items():
            (self.dir / name).parent.mkdir(parents=True, exist_ok=True)
            (self.dir / name).write_bytes(data)

    def popen(self, *args, before=(), **env):
        self.log.write_text("")
        env = dict(self.computer.env, TEST_LOG=port.win(self.log), LR2_QUIET="1") | env
        return subprocess.Popen([*before, "wine", str(self.dir / windows.STARTER), *args], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd="/")

    def start(self, *args, **env):
        """-> the versions that were played, one after another"""
        begin = time.monotonic()
        p = self.popen(*args, **env)
        self.code = p.wait(timeout=100)
        self.took = time.monotonic() - begin
        return self.played()

    def lines(self, what):
        return [l.split()[1] for l in self.log.read_text().splitlines() if l.startswith(what)]

    def played(self):
        return self.lines("play")

    def told(self):
        f = self.updates / "update.log"
        return f.read_text() if f.exists() else ""

    def kept(self):
        return sorted(f.name for f in self.updates.iterdir() if f.is_dir())

    def rest(self):
        """no half things lie about"""
        return [f.name for f in self.updates.iterdir() if not f.is_dir() and f.name not in ("state", "update.log", "started", "off")]

    def whole(self):
        return (self.dir / "game/mine.txt").read_text() == "the player's"


# --- The cases. new() makes a player who has version A.

def case_update(new):
    p = new(where="Käfer Жук & (1)%PATH%")
    p.site.offer(package("B"))
    p.site.slow = 0.05
    assert p.start("/windowed", "two words", 'a"b') == [B], (p.site.asked, list(p.site.files), p.code, p.told(), p.log.read_text())
    assert p.lines("window") == [A] and p.site.loads() == 1 and p.rest() == [] and p.code == 0, (p.log.read_text(), p.rest(), p.code)
    assert f"[{port.win(p.dir)}]" in p.log.read_text() and '/windowed "two words" a\\"b' in p.log.read_text(), p.log.read_text()
    text = (p.dir / "lr2.log").read_text()
    assert "is next" in text and "exit 0x0" in text and "system: Windows" in text and "two words" in text, text
    assert (p.updates / B / "licenses/noise.txt").read_bytes() == package("B")["program/licenses/noise.txt"]
    assert p.start() == [B] and p.site.loads() == 0 and not p.lines("window") and "newest" in p.told(), "the second start fetches nothing"
    p.site.offer(package("C"), zipped(package("C"), zipfile.ZIP_STORED))
    assert p.start() == [C] and p.kept() == sorted([B, C])
    p.site.offer(package("D"))
    assert p.start() == [D] and p.kept() == sorted([C, D]), "only the one before is kept"
    p.site.loads()
    p.site.offer(package("C"))  # wrangler rollback
    assert p.start() == [C] and p.site.loads() == 0 and not p.lines("window"), "back to one that is still here, without a download"
    p.site.offer(package("A"))
    assert p.start() == [A] and p.site.loads() == 0, "back to the one put here by hand"
    assert p.whole() and not p.computer.proxy.others, p.computer.proxy.others


def case_offline(new):
    p = new()
    p.computer.proxy.site = None
    assert p.start() == [A] and "no answer" in p.told(), p.told()
    p = new()
    p.site.silent = "latest"
    assert p.start() == [A] and 5 <= p.took < 10 and "in time" in p.told(), (p.took, p.told())


def case_bad_lists(new):
    p = new()
    good = package("B")
    data = zipped(good)
    for what, change in (("not there", None), ("a page", b"<html>hello</html>"), ("empty", b""), ("huge", b"x" * 10**6)):
        p.site.files = {"/windows/latest.txt": change} if change is not None else {}
        assert p.start() == [A], what
    for change in ({"version": "../../../x"}, {"version": "a" * 15}, {"version": ""}, {"sha256": "b" * 63}, {"size": "1e9"}, {"size": 999999999},
                   {"size": "-5"}, {"time": "$(touch x)"}, {"lr2-plus-windows": 2}):
        p.site.offer(good, data, **change)
        assert p.start() == [A] and p.site.loads() == 0, change


def case_trust(new):
    p = new()
    p.site.offer(package("B"))
    p.site.redirect = "https://example.invalid/windows/latest.txt"
    assert p.start() == [A] and len(p.site.asked) == 1 and not p.computer.proxy.others, "no forwarding"
    p.site.redirect = None
    p.site.asked.clear()
    p.site.context.load_cert_chain(p.tmp.parent / "other.pem", p.tmp.parent / "x.pem")  # nobody that the player's computer trusts
    assert p.start() == [A] and not p.site.asked and "no answer" in p.told(), p.told()
    p.site.context.load_cert_chain(p.tmp.parent / "cert.pem", p.tmp.parent / "key.pem")
    assert p.start() == [B]
    p.site.offer(package("C"))
    p.site.context.load_cert_chain(p.tmp.parent / "name.pem", p.tmp.parent / "name-key.pem")  # trusted, but for another name
    assert p.start() == [B] and "no answer" in p.told(), p.told()


def case_bad_downloads(new):
    p = new()
    good = package("B")
    data = zipped(good)
    zip_path = f"/windows/lr2-plus-windows.{B}.zip"
    p.site.offer(good, data)
    p.site.cut = 100000
    assert p.start() == [A] and ("download failed" in p.told() or "broke off" in p.told()), p.told()
    p.site.cut = None
    p.site.asked.clear()
    assert p.start() == [B] and p.site.asked[-1][1] and p.site.asked[-1][1].startswith("bytes="), ("goes on where it stopped", p.site.asked, p.told())
    p = new()
    p.site.offer(good, data)
    p.site.cut, p.site.ranges = 100000, False
    assert p.start() == [A]
    p.site.cut = None
    assert p.start() == [B], "a site that knows no ranges: from the beginning"
    p = new()
    broken = bytearray(data)
    broken[len(data) // 2] ^= 1
    p.site.offer(good, data)
    p.site.files[zip_path] = bytes(broken)
    assert p.start() == [A] and "damaged" in p.told() and p.rest() == [] and p.kept() == []
    p.site.files[zip_path] = data + b"more"
    assert p.start() == [A] and p.kept() == []
    del p.site.files[zip_path]  # the deploy is only half through
    assert p.start() == [A] and "404" in p.told(), p.told()


def case_bad_packages(new):
    p = new()
    good = package("B")
    data = zipped(good)
    for what, files in (("another version inside", package("C")), ("no program", {k: v for k, v in good.items() if k != "program/LEGORacers2.exe"}),
                        ("a way out", good | {"program/../../../out.txt": b"x"}), ("a drive", good | {"program/C:/out.txt": b"x"}),
                        ("a backslash", good | {"program/..\\out.txt": b"x"}), ("two folders deep", good | {"program/a/b/c": b"x"})):
        p.site.offer(good, zipped(files))
        assert p.start() == [A] and p.kept() == [] and p.rest() == [] and not list(p.tmp.rglob("*out.txt")), what
    r = random.Random(7)
    damaged = []
    for _ in range(6):  # with a checksum that fits: the unpacker must stand it
        d = bytearray(data)
        for _ in range(20):
            d[r.randrange(len(d) - 2000, len(d)) if r.random() < 0.5 else r.randrange(len(d))] = r.randrange(256)
        damaged.append(bytes(d))
    for archive in (os.urandom(50000), data[:len(data) // 2], data[-40000:], *damaged):
        p.site.offer(good, archive)
        ran = p.start()
        assert ran[-1] in (A, B) and p.whole(), (ran, p.told())
        shutil.rmtree(p.updates)
    p.site.offer(good, data)
    assert p.start() == [B] and p.whole()


def case_skipped(new):
    p = new()
    p.site.offer(package("B"))
    p.site.slow = 0.3
    assert p.start(TEST_SKIP="1") == [A] and p.took < 8 and "did not want" in p.told(), (p.took, p.told())
    p.site.slow = None
    p.site.asked.clear()
    assert p.start() == [B] and p.site.asked[-1][1], (p.site.asked, "the rest comes at the next start")


def case_stalled(new):
    p = new()
    p.site.offer(package("B"))
    p.site.silent = ".zip"
    assert p.start() == [A] and 14 < p.took < 25, p.took  # 15 seconds without a byte
    p.site.silent = None
    p.site.loads()
    assert p.start() == [A] and p.site.loads() == 0 and "two hours" in p.told(), ("not again at once", p.told())
    os.utime(p.updates / "late", (time.time() - 7300,) * 2)
    assert p.start() == [B] and p.rest() == []


def case_disk_full(new):
    if subprocess.run(["unshare", "-rm", "true"], capture_output=True).returncode:
        return "left out: no namespaces here"
    for size in (150, 500, 1100):  # KB free: in the download, in the unpacking
        p = new()
        p.site.offer(package("B"))
        p.updates.mkdir()
        p.computer.off()  # its server must see the same disk
        script = (f'mount -t tmpfs -o size={size}k none "{p.updates}" || exit 77; wine "{p.dir}/{windows.STARTER}"; code=$?; wineserver -k; cp "{p.updates}/update.log" '
                  f'"{p.tmp}/told"; ls "{p.updates}" >"{p.tmp}/left"; exit $code')
        env = dict(p.computer.env, TEST_LOG=port.win(p.log), LR2_QUIET="1")
        code = subprocess.run(["unshare", "-rm", "sh", "-c", script], env=env, capture_output=True, timeout=60).returncode
        told, left = (p.tmp / "told").read_text() if (p.tmp / "told").exists() else "", (p.tmp / "left").read_text().split()
        assert code == 0 and p.played() == [A], (size, code, p.played(), told)
        assert not [f for f in left if f.endswith(".zip") or f in ("new", B)], (size, left, told)


def case_new_one_crashes(new):
    p = new()
    p.site.offer(package("B", "crash"))
    assert p.start("/x") == [B, A] and p.code == 0, ("the old one starts by itself", p.played(), p.code)
    assert p.start() == [A] and p.site.loads() == 1 and not p.lines("window") and "did not run here" in p.told()
    p.site.offer(package("C"))
    assert p.start() == [C]
    p.site.offer(package("D") | {"program/LEGORacers2.exe": STAND_IN[:3000]})  # Windows does not even start it
    assert p.start() == [C] and p.start() == [C] and p.code == 0
    p.site.offer(package("B"))
    assert p.start() == [B] and p.whole()
    # Once it has come up, a crash is not a reason to go back.
    p.site.offer(package("E", "good crash"))
    assert p.start() == [ident("E")] and p.code != 0
    assert p.start() == [ident("E")]
    # Neither runs, as without a graphics driver: the new one is not to blame.
    p = new()
    p.site.offer(package("B"))
    assert p.start(TEST_ALL_FAIL="1") == [B, A] and p.code == 3
    assert p.start() == [B]


def case_new_one_hangs(new):
    p = new()
    p.site.offer(package("B", "hang"))
    for _ in range(2):
        p.popen()
        wait_for(lambda: p.played() == [B], 30)
        p.computer.off()
    assert p.start() == [A] and p.start() == [A]
    # Left at once twice, by the player: that is no sign of anything.
    p = new()
    p.site.offer(package("B", "quit"))
    assert [p.start() for _ in range(4)] == [[B]] * 4


def case_turned_off(new):
    p = new()
    p.site.offer(package("B"))
    p.updates.mkdir()
    (p.updates / "off").touch()
    assert p.start() == [A] and not p.site.asked
    (p.updates / "off").unlink()
    assert p.start() == [B]
    p.site.offer(package("C"))
    (p.updates / "off").touch()
    assert p.start() == [B], "off keeps the version, it does not go back"


def case_by_hand(new):
    p = new()
    p.site.offer(package("B"))
    assert p.start() == [B]
    p.put(package("C", when=2000, kind="own"))  # tried before the site has it
    assert p.start() == [C] and "made by hand" in p.told(), "a package put here by hand goes before the updates"
    p.site.offer(package("D", when=3000))
    assert p.start() == [D]
    p.put(package("A"))
    assert p.start() == [D], "the site's own package follows the site"


def case_damaged_folder(new):
    p = new()
    p.site.offer(package("B"))
    assert p.start() == [B]
    p.site.files = {}
    state = p.updates / "state"
    kept = state.read_text()
    for text in ("", "\n", "a b", "rubbish " * 50, f"{A} ../../x - ok -\n", f"{A} {B} {A} many -\n"):
        state.write_text(text)
        assert p.start()[0] in (A, B) and p.code == 0, text
        (p.updates / "started").unlink(missing_ok=True)
    state.write_text(kept)
    shutil.rmtree(p.updates / B)
    assert p.start() == [A]
    p = new()
    p.site.offer(package("B"))
    p.dir.chmod(0o555)  # cannot be written to
    try:
        assert p.start() == [A] and not p.site.asked
    finally:
        p.dir.chmod(0o755)
    shutil.rmtree(p.dir / "program")  # started from inside the zip file
    assert p.start() == [] and p.code == 2


def case_broken_updater(new):
    p = new()
    p.put({"program/update.exe": b"MZ rubbish"})
    assert p.start() == [A] and p.code == 0


def case_two_at_once(new):
    p = new()
    p.site.offer(package("B"))
    p.site.slow = 0.2
    q = p.popen()
    wait_for(lambda: p.lines("window"), 30)
    r = subprocess.run(["wine", str(p.dir / windows.STARTER)], env=dict(p.computer.env, TEST_LOG=port.win(p.log), LR2_QUIET="1"), capture_output=True, timeout=30)
    assert p.played() == [A] and r.returncode == 0, "the second does not wait"
    q.wait(timeout=30)
    assert p.played() == [A, B]


def broken_off(new, seed):
    """The power goes at some moment; the next start always plays something whole, and the update arrives in the end."""
    r = random.Random(seed)
    for _ in range(4):
        p = new()
        p.site.offer(package("B"))
        p.site.slow = 0.01
        p.popen()
        time.sleep(r.uniform(0.3, 3))
        p.computer.off()
        assert p.start() == [B], p.told()
        assert p.rest() == [] and p.kept() == [B] and p.whole(), (p.rest(), p.kept())


def case_broken_off(new):
    broken_off(new, 5)


def case_broken_off_again(new):
    broken_off(new, 6)


def real(tmp, computer, game, offered):
    """The real package, and the game itself. The first is put there by hand; the second comes from the site."""
    source = windows.BUILD / windows.NAME
    files = {f.relative_to(source).as_posix(): f.read_bytes() for f in source.rglob("*") if f.is_file()}
    p = Player(tmp, computer, files | {"program/BUILD": b"0123456789abcdef 1000 site\n"}, "LEGO Racers Ж")
    shutil.rmtree(p.dir / "game")
    (p.dir / "game").symlink_to(game)  # beside the starter: an update must find it too
    p.site = computer.proxy.site = WindowsSite(tmp)
    if offered:
        p.site.files = {f"/windows/{f.name}": f.read_bytes() for f in Path(offered).iterdir()}
    else:
        p.site.slow = 0.01
        p.site.offer(files, (windows.BUILD / f"{windows.NAME}.zip").read_bytes())
    version = files["program/BUILD"].decode().split()[0]
    (p.tmp / "user").mkdir()

    def play(want, seconds=60):
        """starts it, waits until the version that should run has come up, then switches the computer off"""
        begin = time.time()
        p.popen("/windowed", "/skipintro", LR2_USER_DIR=port.win(p.tmp / "user"), SDL_AUDIO_DRIVER="dummy")
        state = p.updates / "state"
        try:
            end = time.monotonic() + seconds
            started = p.updates / "started"
            while not started.exists() or started.stat().st_mtime < begin or state.read_text().split()[1] != want:
                assert time.monotonic() < end, (f"{want} did not come up", (p.dir / "lr2.log").read_text(errors="replace"), p.told())
                time.sleep(0.1)
            if os.environ.get("LR2_PICTURES"):
                subprocess.run(["import", "-window", "root", f"{os.environ['LR2_PICTURES']}/windows-{want}.png"], capture_output=True)
        finally:
            computer.off()
        return (p.dir / "lr2.log").read_text(errors="replace")
    text = play(version)
    assert "is next" in text, text
    print(f"ok   the real package: updated to {version}, the game came up", flush=True)
    p.site.asked.clear()
    play(version)
    assert p.site.loads() == 0
    print("ok   the next start: at once", flush=True)
    if not offered:
        p.site.offer(files | {"program/BUILD": b"fedcba9876543210 1000 site\n", "program/LEGORacers2.exe": files["program/LEGORacers2.exe"][:3000000]})
        play(version)
        state = (p.updates / "state").read_text().split()
        assert state[1] == version and state[4] == "fedcba9876543210", state
        print("ok   a program that is cut off: back to the one before, by itself", flush=True)


def certificate(tmp, name, key, host):
    subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-days", "2", "-subj", f"/CN={host}", "-addext",
                    f"subjectAltName=DNS:{host}", "-keyout", str(tmp / key), "-out", str(tmp / f"{name}.pem")], check=True, capture_output=True)


def main():
    global STARTER, STAND_IN, REAL
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("names", nargs="*")
    p.add_argument("--real", action="store_true")
    p.add_argument("--site", default="")
    p.add_argument("--game", type=Path, default=ROOT / "build-game")
    a = p.parse_args()
    cases = {n[5:]: f for n, f in globals().items() if n.startswith("case_")}
    if set(a.names) - set(cases):
        p.error(f"the cases: {', '.join(cases)}")
    REAL = a.real or bool(a.site)
    if REAL and "DISPLAY" not in os.environ:
        p.error("--real needs a display")
    if a.site and not os.environ.get("LR2_OFFERED"):  # what the running site has, before the way to it is closed
        os.environ["LR2_OFFERED"] = offered = tempfile.mkdtemp(prefix="offered-", dir=windows.BUILD)
        base = a.site.rstrip("/") + "/windows/"
        listed = urllib.request.urlopen(base + "latest.txt").read()
        name = f"lr2-plus-windows.{dict(l.split() for l in listed.decode().splitlines())['version']}.zip"
        for file, data in (("latest.txt", listed), (name, urllib.request.urlopen(base + name).read())):
            (Path(offered) / file).write_bytes(data)
    if not os.environ.get("LR2_ALONE"):
        me = [str(os.getuid()), str(os.getgid())]
        inner = f'ip link set lo up && exec unshare --map-user={me[0]} --map-group={me[1]} "$@"'
        os.environ["LR2_ALONE"] = "1"
        os.execvp("unshare", ["unshare", "-rn", "sh", "-c", inner, "sh", sys.executable, *sys.argv])
    try:
        socket.create_connection(("1.1.1.1", 443), 1).close()
        sys.exit("this test is not alone")
    except OSError:
        pass
    windows.BUILD.mkdir(exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix="update-", dir=windows.BUILD))
    computers = []
    failed = 0
    try:
        for name, key, host in (("cert", "key.pem", "goldenbrick.racing"), ("other", "x.pem", "goldenbrick.racing"), ("name", "name-key.pem", "example.invalid")):
            certificate(tmp, name, key, host)
        windows.starter(tmp / "start.exe")
        windows.run([windows.tool("x86_64-w64-mingw32-clang++"), "-std=gnu++17", "-O1", "-mwindows", "-static", windows.WINDOWS / "start_test.cpp", "-o", tmp / "test.exe",
                     "-lcrypt32", "-Wl,-s"], "the stand-in")
        STARTER, STAND_IN = (tmp / "start.exe").read_bytes(), (tmp / "test.exe").read_bytes()
        prefix = tmp / "prefix"
        for name in ("cert", "name"):
            subprocess.run(["openssl", "x509", "-in", str(tmp / f"{name}.pem"), "-outform", "DER", "-out", str(tmp / f"{name}.der")], check=True)
        first_prefix(prefix, [tmp / "cert.der", tmp / "name.der"])
        for i in range(1 if REAL else WORKERS):
            subprocess.run(["cp", "-al", str(prefix), str(tmp / f"p{i}")], check=True)
        with concurrent.futures.ThreadPoolExecutor(WORKERS) as pool:
            computers += pool.map(Computer, sorted(tmp.glob("p[0-9]")))
        if REAL:
            real(tmp, computers[0], a.game.resolve(), os.environ.get("LR2_OFFERED"))
            return 0
        free = queue.Queue()
        for c in computers:
            free.put(c)

        def one(name):
            c = free.get()
            made = []
            begin = time.monotonic()

            def new(*args, **more):
                made.append(Player(tmp, c, *args, **more))
                return made[-1]
            try:
                return name, cases[name](new) or f"{time.monotonic() - begin:.0f} s"
            except Exception:
                return name, traceback.format_exc() + "".join(f"\n--- {q.dir}: {q.told()}" for q in made[-1:]) + "\nFAILED"
            finally:
                for q in made:
                    q.site.server.server_close()
                free.put(c)
        names = a.names or list(cases)
        with concurrent.futures.ThreadPoolExecutor(len(computers)) as pool:
            for name, text in pool.map(one, names):
                bad = text.endswith("FAILED")
                failed += bad
                print(f"{'FAIL' if bad else 'ok  '} {name} {text}", flush=True)
        print(f"{len(names) - failed} of {len(names)} passed")
        return failed > 0
    finally:
        for c in computers:
            c.off()
        shutil.rmtree(tmp, ignore_errors=True)
        if "LR2_OFFERED" in os.environ:
            shutil.rmtree(os.environ["LR2_OFFERED"], ignore_errors=True)


if __name__ == "__main__":
    code = main()
    sys.stdout.flush()
    os._exit(code)  # as in update_test.py
