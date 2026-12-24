#!/usr/bin/env python3
"""The Linux package's updates (LINUX.md "Updates"): the real lr2.sh and update.sh against a site on this computer.

  python3 tools/update_test.py [NAME...] [--sh dash]       every way it can go, with small stand-ins for the program; under a minute
  python3 tools/update_test.py --real [--game DIR]         the package of tools/linux.py itself: a whole update, then a broken one, with the
                                                           game played (needs a display, Xvfb will do; DIR: default build-game). LR2_PICTURES=DIR keeps its pages' pictures
  python3 tools/update_test.py --site http://127.0.0.1:8788   as --real, but the package comes from a running "site.mjs local"

The scripts know no other address than https://goldenbrick.racing. So a "curl" in front of the system's sends that name to this
computer, with a certificate made here; everything else about the connection is as for a player. --sh: the shell that is "sh" (default:
all of dash and bash that are there; SteamOS has bash). Everything lies in a temporary folder and is removed.
"""
import argparse
import concurrent.futures
import hashlib
import http.server
import io
import os
import random
import shutil
import signal
import ssl
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import traceback
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LINUX = ROOT / "port/linux"
SCRIPTS = ("lr2.sh", "play.sh", "update.sh", "launcher.sh", "add-to-steam.sh")
# The stand-in: writes down what was started, then does what its version is for.
PROGRAM = """#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
if [ "$1" = /updating ]; then
	echo "window $(cat "$here/BUILD")" >>"$TEST_LOG"
	[ -n "$TEST_SKIP" ] && sleep "$TEST_SKIP" && touch "$LR2_UPDATE_SKIP" && exit 0
	exec sleep 100
fi
echo "play $(cat "$here/BUILD") [$LR2_INSTALL] $#:$*" >>"$TEST_LOG"
[ -n "$TEST_ALL_FAIL" ] && exit 1
"""
GOOD, CRASH, HANG, QUIT = 'touch "$LR2_STARTED"\n', "kill -SEGV $$\n", "exec sleep 100\n", "exit 0\n"


def ident(name):
    return hashlib.sha256(name.encode()).hexdigest()[:16]


def tarball(files):
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode="w:gz") as t:
        for name, data in files.items():
            m = tarfile.TarInfo("lr2-plus-linux/" + name)
            m.size, m.mode = len(data), 0o755 if name.endswith(".sh") or name == "LEGORacers2" else 0o644
            t.addfile(m, io.BytesIO(data))
    return out.getvalue()


def package(name, does=GOOD, when=1000, kind="site", **other):
    """The files of a small package. A name is a version."""
    files = {s: (LINUX / s).read_bytes() for s in SCRIPTS}
    files |= {"LEGORacers2": (PROGRAM + does).encode(), "VERSION": name.encode() + b"\n", "BUILD": f"{ident(name)} {when} {kind}\n".encode(),
              "noise": random.Random(name).randbytes(300000)}
    return files | other


class Site:
    """https on this computer. .files: path -> bytes; the rest: how badly it does it."""

    def __init__(self, tmp, upstream=None):
        site, self.files, self.asked = self, {}, []
        self.slow = self.cut = self.silent = self.ranges = self.redirect = None
        self.ranges = True

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def do_GET(self):
                self.path = self.path.removeprefix("https://goldenbrick.racing:443")  # Wine, through a proxy
                site.asked.append((self.path, self.headers.get("Range")))
                if site.silent and site.silent in self.path:
                    time.sleep(20)
                    return
                if site.redirect:
                    self.send_response(302)
                    self.send_header("Location", site.redirect)
                    self.end_headers()
                    return
                if upstream:
                    try:
                        with urllib.request.urlopen(upstream + self.path) as r:
                            data = r.read()
                    except urllib.error.HTTPError:
                        data = None
                else:
                    data = site.files.get(self.path)
                if data is None:
                    self.send_error(404)
                    return
                start = 0
                if self.headers.get("Range") and site.ranges:
                    start = int(self.headers["Range"].split("=")[1].split("-")[0])
                    self.send_response(206)
                    self.send_header("Content-Range", f"bytes {start}-{len(data) - 1}/{len(data)}")
                else:
                    self.send_response(200)
                self.send_header("Content-Length", str(len(data) - start))
                self.end_headers()
                body, big = data[start:], self.path.endswith((".gz", ".zip"))
                if site.cut and big:
                    self.wfile.write(body[:site.cut])
                    self.connection.close()
                    return
                for i in range(0, len(body), 20000):
                    self.wfile.write(body[i:i + 20000])
                    if site.slow and big:
                        time.sleep(site.slow)

            def handle(self):
                try:
                    super().handle()
                except OSError:
                    pass
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.server.daemon_threads = True
        self.server.handle_error = lambda *a: None
        context = self.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(tmp / "cert.pem", tmp / "key.pem")
        self.server.socket = context.wrap_socket(self.server.socket, server_side=True, do_handshake_on_connect=False)
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def offer(self, files, archive=None, **change):
        data = archive or tarball(files)
        version, when, _ = files["BUILD"].decode().split()
        fields = {"lr2-plus-linux": 1, "version": version, "time": when, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "netplay": 0} | change
        self.files = {"/linux/latest.txt": "".join(f"{k} {v}\n" for k, v in fields.items()).encode(), f"/linux/lr2-plus-linux.{version}.tar.gz": data}

    def loads(self):
        """how often a package was asked for since the last time"""
        n = sum(p.endswith(".gz") for p, _ in self.asked)
        self.asked.clear()
        return n

    def stop(self):
        self.server.shutdown()
        self.server.server_close()


class Player:
    """An installed package, its owner's home, and a site"""

    def __init__(self, tmp, shell, files=None, where="lr2 plus"):
        self.tmp, self.shell = Path(tempfile.mkdtemp(dir=tmp)), shell
        self.home, self.dir, self.bin, self.log = self.tmp / "home", self.tmp / where, self.tmp / "bin", self.tmp / "log"
        for d in (self.home / "saves", self.dir, self.bin):
            d.mkdir(parents=True)
        self.site = Site(tmp)
        self.certificate = tmp / "cert.pem"
        self.wrap(self.site.port)
        if shell:
            (self.bin / "sh").symlink_to(shell)
        (self.home / "saves/GameSave").write_bytes(b"a save")
        (self.home / ".curlrc").write_text('url = "http://127.0.0.1:1/"\ninsecure\n')  # must not be read
        self.put(files or package("A"))
        (self.dir / "game").mkdir()
        (self.dir / "game/mine.txt").write_text("the player's")

    def wrap(self, port):
        (self.bin / "curl").write_text(f'#!/bin/sh\n[ -z "$LD_LIBRARY_PATH$LD_PRELOAD" ] || exit 99\nexec {shutil.which("curl")} "$@" '
                                       f"--connect-to goldenbrick.racing:443:127.0.0.1:{port} --cacert '{self.certificate}'\n")
        (self.bin / "curl").chmod(0o755)

    def put(self, files):
        """by hand, as the first time"""
        for name, data in files.items():
            (self.dir / name).write_bytes(data)
            (self.dir / name).chmod(0o755 if name.endswith(".sh") or name == "LEGORacers2" else 0o644)

    def popen(self, *args, before=(), **env):
        self.log.write_text("")
        env = dict(os.environ, HOME=str(self.home), XDG_CACHE_HOME=str(self.home / "cache"), PATH=f"{self.bin}:{os.environ['PATH']}", TEST_LOG=str(self.log), TMPDIR=str(self.tmp),
                   LD_LIBRARY_PATH="/steam/runtime") | env
        for k in ("DISPLAY", "WAYLAND_DISPLAY", "LR2_GAME_DIR", "LR2_USER_DIR"):
            env.pop(k, None)
        return subprocess.Popen([*before, *([self.shell] if self.shell else []), str(self.dir / "lr2.sh"), *args], env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, start_new_session=True, cwd=self.tmp)

    def start(self, *args, **env):
        """-> the versions that were played, one after another"""
        begin = time.monotonic()
        p = self.popen(*args, **env)
        self.output = p.communicate(timeout=100)[0].decode()
        self.code, self.took = p.returncode, time.monotonic() - begin
        return self.played()

    def played(self):
        return [l.split()[1] for l in self.log.read_text().splitlines() if l.startswith("play")]

    def windows(self):
        return self.log.read_text().count("window ")

    def told(self):
        f = self.dir / "updates/update.log"
        return f.read_text() if f.exists() else ""

    def kept(self):
        return sorted(f.name for f in (self.dir / "updates").iterdir() if f.is_dir())

    def rest(self):
        """no half things lie about"""
        return [f.name for f in (self.dir / "updates").iterdir() if f.is_dir() is False and f.name not in ("state", "lock", "update.log", "started", "off")]

    def whole(self):
        return (self.home / "saves/GameSave").read_bytes() == b"a save" and (self.dir / "game/mine.txt").read_text() == "the player's"


A, B, C, D = map(ident, "ABCD")


def session(p):
    """all that lr2.sh has started (timeout makes a process group of its own)"""
    for d in Path("/proc").iterdir():
        try:
            if d.name.isdigit() and os.getsid(int(d.name)) == p.pid:
                yield int(d.name)
        except OSError:
            pass


def kill(p):
    for _ in range(3):  # what was being started meanwhile, too
        for pid in session(p):
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
    p.wait()
    p.stdout.close()


def wait_for(test, seconds=10):
    end = time.monotonic() + seconds
    while not test():
        assert time.monotonic() < end, "waited too long"
        time.sleep(0.02)


# --- The cases. new() makes a player who has version A.

def case_update(new):
    p = new()
    p.site.offer(package("B"))
    p.site.slow = 0.05
    assert p.start("/windowed", "two words") == [B], p.output + p.told()
    assert p.windows() == 1 and p.site.loads() == 1 and p.rest() == [] and p.code == 0, (p.log.read_text(), p.rest(), p.code)
    assert f"[{p.dir}] 2:/windowed two words" in p.log.read_text()
    assert (p.dir / "lr2.log").read_text().count("next") == 1
    assert p.start() == [B] and p.site.loads() == 0 and p.windows() == 0, "the second start fetches nothing"
    p.site.offer(package("C"))
    assert p.start() == [C] and p.kept() == sorted([B, C])
    p.site.offer(package("D"))
    assert p.start() == [D] and p.kept() == sorted([C, D]), "only the one before is kept"
    p.site.loads()
    p.site.offer(package("C"))  # wrangler rollback
    assert p.start() == [C] and p.site.loads() == 0 and p.windows() == 0, "back to one that is still here, without a download"
    p.site.offer(package("A"))
    assert p.start() == [A] and p.site.loads() == 0, "back to the one put here by hand"
    assert p.whole()


def case_offline(new):
    p = new()
    p.wrap(1)
    assert p.start() == [A] and p.took < 4 and "no answer" in p.told()
    p = new()
    p.site.silent = "latest"
    assert p.start() == [A] and p.took < 8, p.took
    p = new()
    (p.bin / "curl").write_text("#!/bin/sh\nexit 6\n")  # no name service
    assert p.start() == [A]


def case_bad_lists(new):
    p = new()
    good = package("B")
    data = tarball(good)
    for what, change in (("not there", None), ("a page", b"<html>hello</html>"), ("empty", b""), ("huge", b"x" * 10**6)):
        p.site.files = {"/linux/latest.txt": change} if change is not None else {}
        assert p.start() == [A], what
    for change in ({"version": "../../../x"}, {"version": "a" * 15}, {"version": ""}, {"sha256": "b" * 63}, {"size": "1e9"}, {"size": 999999999},
                   {"size": "-5"}, {"time": "$(touch x)"}, {"lr2-plus-linux": 2}):
        p.site.offer(good, data, **change)
        assert p.start() == [A] and p.site.loads() == 0, change
    p.site.offer(good, data)
    p.site.redirect = "https://example.invalid/linux/latest.txt"
    assert p.start() == [A] and len(p.site.asked) == 1, "no forwarding"
    p.site.redirect = None
    p.certificate = p.tmp / "other.pem"  # nobody that the player's computer trusts
    shutil.copy(p.tmp.parent / "other.pem", p.certificate)
    p.wrap(p.site.port)
    p.site.loads()
    assert p.start() == [A] and not p.site.asked and "(60)" in p.told(), p.told()


def case_bad_downloads(new):
    p = new()
    good = package("B")
    data = tarball(good)
    p.site.offer(good, data)
    p.site.cut = 100000
    assert p.start() == [A] and "download failed" in p.told(), p.told()
    p.site.cut = None
    p.site.asked.clear()
    assert p.start() == [B] and p.site.asked[-1][1] == "bytes=100000-", "goes on where it stopped"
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
    p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"] = bytes(broken)
    assert p.start() == [A] and "damaged" in p.told() and p.rest() == [] and p.kept() == []
    p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"] = data + b"more"
    assert p.start() == [A] and p.kept() == []
    del p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"]  # the deploy is only half through
    assert p.start() == [A] and "(22)" in p.told()
    for what, files in (("another version inside", package("C")), ("no program", {k: v for k, v in good.items() if k != "LEGORacers2"})):
        p.site.offer(good, tarball(files))
        assert p.start() == [A] and p.kept() == [] and p.rest() == [], what
    p.site.offer(good, os.urandom(50000))
    assert p.start() == [A] and "unpacked" in p.told()
    p.site.offer(good, data)
    assert p.start() == [B] and p.whole()


def case_slow_and_skipped(new):
    p = new()
    p.site.offer(package("B"))
    p.site.slow = 0.3
    assert p.start(TEST_SKIP="1") == [A] and p.took < 4 and "did not want" in p.told(), (p.took, p.told())
    p.site.slow = None
    p.site.asked.clear()
    assert p.start() == [B] and p.site.asked[-1][1], (p.site.asked, "the rest comes at the next start")
    p = new()
    p.site.offer(package("B"))
    p.site.silent = ".gz"
    assert p.start() == [A] and 14 < p.took < 25, p.took  # 15 seconds without a byte
    p.site.silent = None
    p.site.loads()
    assert p.start() == [A] and p.site.loads() == 0 and "two hours" in p.told(), "not again at once"
    os.utime(p.dir / "updates/late", (time.time() - 7300,) * 2)
    assert p.start() == [B] and p.rest() == []


def case_disk_full(new):
    if subprocess.run(["unshare", "-rm", "true"], capture_output=True).returncode:
        return "left out: no namespaces here"
    for size in (150, 400, 550):  # KB free: in the download, in the unpacking
        p = new()
        p.site.offer(package("B"))
        updates = p.dir / "updates"
        updates.mkdir()
        script = f'mount -t tmpfs -o size={size}k none "{updates}" || exit 77; {p.shell or "sh"} "{p.dir}/lr2.sh"; code=$?; cp "{updates}/update.log" "{p.tmp}/told"; ls "{updates}" >"{p.tmp}/left"; exit $code'
        real, p.popen = p.popen, None
        q = real(before=("unshare", "-rm", "sh", "-c", script))
        output = q.communicate(timeout=60)[0].decode()
        assert q.returncode == 0, output
        ran, left = p.played(), (p.tmp / "left").read_text().split()
        assert ran == [A], (size, ran, (p.tmp / "told").read_text())
        assert not [f for f in left if f.endswith(".gz") or f == "new" or f == B], (size, left)


def case_new_one_crashes(new):
    p = new()
    p.site.offer(package("B", CRASH))
    assert p.start("/x") == [B, A] and p.code == 0, "the old one starts by itself"
    assert p.start() == [A] and p.site.loads() == 1 and p.windows() == 0 and "did not run here" in p.told()
    p.site.offer(package("C"))
    assert p.start() == [C]
    p.site.offer(package("D", "exit 127\n"))
    assert p.start() == [D, C] and p.start() == [C]
    p.site.offer(package("B"))
    assert p.start() == [B] and p.whole()
    # Once it has come up, a crash is not a reason to go back.
    p.site.offer(package("E", GOOD + CRASH))
    assert p.start() == [ident("E")] and p.code == 139
    assert p.start() == [ident("E")]
    # Neither runs, as without a graphics driver: the new one is not to blame.
    p = new()
    p.site.offer(package("B"))
    assert p.start(TEST_ALL_FAIL="1") == [B, A] and p.code == 1 and "error" in p.output
    assert p.start() == [B]
    # No game files where the player said: nor here.
    p = new()
    p.site.offer(package("B"))
    assert p.start(str(p.home)) == [] and p.code == 78 and p.start() == [B]


def case_new_one_hangs(new):
    p = new()
    p.site.offer(package("B", HANG))
    for _ in range(2):
        q = p.popen()
        wait_for(lambda: p.played() == [B])
        kill(q)  # everything at once, as a battery that is empty
    assert p.start() == [A] and p.start() == [A]
    # Left at once twice, by the player: that is no sign of anything.
    p = new()
    p.site.offer(package("B", QUIT))
    assert [p.start() for _ in range(4)] == [[B]] * 4


def case_turned_off(new):
    p = new()
    p.site.offer(package("B"))
    (p.dir / "updates").mkdir()
    (p.dir / "updates/off").touch()
    assert p.start() == [A] and not p.site.asked
    (p.dir / "updates/off").unlink()
    assert p.start() == [B]
    p.site.offer(package("C"))
    (p.dir / "updates/off").touch()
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
    state = p.dir / "updates/state"
    kept = state.read_text()
    for text in ("", "\n", "a b", "rubbish " * 50, f"{A} ../../x - ok -\n", f"{A} {B} {A} many -\n"):
        state.write_text(text)
        assert p.start()[0] in (A, B) and p.code == 0, text
        p.dir.joinpath("updates/started").unlink(missing_ok=True)
    state.write_text(kept)
    shutil.rmtree(p.dir / "updates" / B)
    assert p.start() == [A]
    p = new()
    p.site.offer(package("B"))
    p.dir.chmod(0o555)  # cannot be written to
    try:
        assert p.start() == [A] and not p.site.asked
    finally:
        p.dir.chmod(0o755)


def case_broken_update_script(new):
    (p := new()).put({"update.sh": b"#!/bin/sh\nsleep 1000\n"})
    (p.bin / "timeout").write_text(f'#!/bin/sh\n[ "$1 $2 $3" = "-k 5 150" ] || exit 1\nshift 3\nexec {shutil.which("timeout")} -k 1 2 "$@"\n')
    (p.bin / "timeout").chmod(0o755)
    assert p.start() == [A] and 2 <= p.took < 6
    p.put({"update.sh": b"if then ((\n"})
    assert p.start() == [A]


def case_two_at_once(new):
    p = new()
    p.site.offer(package("B"))
    p.site.slow = 0.1
    q = p.popen()
    wait_for(lambda: p.windows())
    r = subprocess.run([*([p.shell] if p.shell else []), str(p.dir / "lr2.sh")], capture_output=True, timeout=30, env=dict(
        os.environ, HOME=str(p.home), PATH=f"{p.bin}:{os.environ['PATH']}", TEST_LOG=str(p.log)))
    assert p.played() == [A] and r.returncode == 0, "the second does not wait"
    q.communicate(timeout=30)
    assert p.played() == [A, B]


def case_broken_off(new):
    """The power goes at some moment; the next start always plays something whole, and the update arrives in the end."""
    r = random.Random(5)
    for _ in range(12):
        p = new()
        p.site.offer(package("B"))
        p.site.slow = 0.01
        q = p.popen()
        time.sleep(r.uniform(0.05, 1.2))
        kill(q)
        assert p.start() == [B], p.told()
        assert p.rest() == [] and p.kept() == [B] and p.whole()
        p.site.stop()


def case_install(new):
    """port/linux/install.sh, as "curl ... | sh" runs it"""
    p = new()
    script = (LINUX / "install.sh").read_text()
    steam = b"#!/bin/sh\necho steam \"$*\" >>\"$TEST_LOG\"\nexit ${TEST_STEAM:-2}\n"

    def install(*args, text=script, code=0, **env):
        p.log.write_text("")
        env = dict(os.environ, HOME=str(p.home), PATH=f"{p.bin}:{os.environ['PATH']}", TEST_LOG=str(p.log), LD_LIBRARY_PATH="/steam/runtime") | env
        env.pop("XDG_DATA_HOME", None)
        r = subprocess.run([p.shell or "sh", "-s", "--", *args], input=text, env=env, capture_output=True, text=True, cwd=p.tmp, timeout=60)
        assert r.returncode == code, r.stdout + r.stderr
        assert not list(p.home.glob("*.new.*")), "nothing half is left"
        return r.stdout + r.stderr
    folder = p.home / "lr2-plus-linux"
    p.site.offer(package("B", **{"add-to-steam.sh": steam}))
    for cut in (200, 1500, 3000, len(script) - 12):  # half a script does nothing
        r = subprocess.run([p.shell or "sh"], input=script[:cut], env=dict(os.environ, HOME=str(p.home), PATH=f"{p.bin}:{os.environ['PATH']}"), capture_output=True, text=True)
        assert not folder.exists() and not p.site.asked, r
    data = p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"]
    p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"] = data[:-1] + b"x"
    assert "damaged" in install(code=1) and not folder.exists()
    p.site.files[f"/linux/lr2-plus-linux.{B}.tar.gz"] = data
    assert "steam --later" not in install("--no-steam") + p.log.read_text()
    assert (folder / "BUILD").read_text().split()[0] == B and os.access(folder / "LEGORacers2", os.X_OK)
    menu = p.home / ".local/share/applications/lr2-plus.desktop"
    assert f'Exec="{folder}/lr2.sh"\n' in menu.read_text()
    p.dir, first = folder, p.dir
    assert p.start() == [B]
    # Again, over it: the updates and what is the player's stay
    (folder / "game").mkdir()
    (folder / "game/mine.txt").write_text("the player's")
    p.site.offer(package("C", **{"add-to-steam.sh": steam}))
    assert "Renewed" in install() and p.log.read_text() == "steam --later\n"
    assert p.start() == [C] and p.whole()
    assert "could not be added" in install(TEST_STEAM="1") and "could not" not in install(TEST_STEAM="0")
    assert "does not know" in install("--rubbish", code=1)
    shutil.rmtree(folder)
    folder.mkdir()
    (folder / "something").touch()
    assert "something else" in install(code=1) and [f.name for f in folder.iterdir()] == ["something"]
    shutil.rmtree(folder)
    p.wrap(1)
    assert "no answer" in install(code=1)
    p.dir = first


def pages(tmp):
    """The program's own part, by scripted pad: the page while a download goes on, and the row that turns updates off."""
    d = tmp / "pages"
    (d / "updates").mkdir(parents=True)
    (d / "part").write_bytes(bytes(1500000))
    off = d / "updates/off"

    def run(pad, frames, *args):
        env = dict(os.environ, HOME=str(d), LR2_USER_DIR=str(d / "user"), LR2_REPLAY=str(d / "state.txt"), LR2_REPLAY_PADS="deck", LR2_REPLAY_PAD=pad, LR2_REPLAY_FRAMES=str(frames),
                   LR2_FRAMEDUMP=str(frames - 5), LR2_FRAMEDUMP_DIR=str(PICTURES or d), SDL_AUDIO_DRIVER="dummy", LR2_INSTALL=str(d), LR2_UPDATE_FILE=str(d / "part"),
                   LR2_UPDATE_SIZE="4183213", LR2_UPDATE_SKIP=str(d / "skip"))
        subprocess.run([str(ROOT / "build-linux/LEGORacers2"), "/windowed", *args], env=env, cwd=d, capture_output=True, timeout=60)
    run("", 60, "/updating")
    assert not (d / "skip").exists(), "nobody pressed anything"
    for button in "BA":
        run(f"1:{button}:60", 200, "/updating")
        assert (d / "skip").exists(), button
        (d / "skip").unlink()
    print("ok   the page while it loads: goes on by itself, A and B leave it", flush=True)
    # Without game files the settings are the third row from the top (with "Find the game's files" first), and "Updates" is above "Back".
    to = "1:DOWN:60,1.4:A:60,1.8:UP:60,2.2:UP:60,2.6:RIGHT:60"
    run(to, 101, "/setup")
    assert off.exists(), "turned off"
    run(to.replace("RIGHT", "LEFT"), 102, "/setup")
    assert not off.exists(), "and on again"
    print("ok   the launcher's row turns updates off and on", flush=True)


PICTURES = os.environ.get("LR2_PICTURES")


def real(tmp, shell, game, upstream):
    """The real package, and the game itself. The first is put there by hand; the second comes from the site."""
    subprocess_env = {k: v for k, v in os.environ.items() if k in ("DISPLAY", "VK_ICD_FILENAMES", "XAUTHORITY")}
    if "DISPLAY" not in subprocess_env:
        sys.exit("--real needs a display")
    source = ROOT / "build-linux/lr2-plus-linux"
    files = {f.relative_to(source).as_posix(): f.read_bytes() for f in source.rglob("*") if f.is_file()}
    if files["BUILD"].split()[2] != b"site":
        sys.exit("--real needs a package that follows the site: python3 tools/linux.py package --site")
    first = files | {"BUILD": b"0123456789abcdef 1000 site\n"}
    p = Player(tmp, shell, {k: v for k, v in first.items() if "/" not in k}, "lr2-plus-linux")
    shutil.rmtree(p.dir / "game")
    (p.dir / "game").symlink_to(game)  # beside lr2.sh, as earlier versions wanted it: an update must find it too
    p.site.stop()
    p.site = Site(tmp, upstream)
    p.wrap(p.site.port)
    if not upstream:
        p.site.slow = 0.01
        p.site.offer(files)
    version = files["BUILD"].decode().split()[0]

    def play(want, seconds=60):
        """starts it, waits until the version that should run has come up, then ends it as Steam does"""
        env = dict(os.environ, HOME=str(p.home), PATH=f"{p.bin}:{os.environ['PATH']}", LR2_USER_DIR=str(p.home / "user"), SDL_AUDIO_DRIVER="dummy",
                   LR2_GFX_NOPRESENT="1", LD_LIBRARY_PATH="")
        env.pop("WAYLAND_DISPLAY", None)
        q = subprocess.Popen([str(p.dir / "lr2.sh"), "/windowed", "/skipintro"], env=env, start_new_session=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        try:
            exe, seen = None, set()
            end = time.monotonic() + seconds
            while time.monotonic() < end and not (p.dir / "updates/started").exists() or exe != want:
                assert time.monotonic() < end, (f"{want} did not come up, {exe} ran", (p.dir / "lr2.log").read_text(), p.told())
                for pid in session(q):
                    try:
                        target = os.readlink(f"/proc/{pid}/exe")
                        if target.endswith("LEGORacers2"):
                            window = b"/updating" in Path(f"/proc/{pid}/cmdline").read_bytes()
                            name = Path(target).parent.name
                            seen.add(("window " if window else "") + name)
                            exe = exe if window else name
                    except OSError:
                        pass
                time.sleep(0.02)
        finally:
            kill(q)
        return seen

    seen = play(version)
    assert "window lr2-plus-linux" in seen or upstream, seen
    print(f"ok   the real package: updated to {version}, the game came up; seen: {', '.join(sorted(seen))}", flush=True)
    seen = play(version)
    assert seen == {version}, seen
    print("ok   the next start: at once", flush=True)
    if not upstream:
        broken = files | {"BUILD": b"fedcba9876543210 1000 site\n", "LEGORacers2": files["LEGORacers2"][:3000000]}
        p.site.offer(broken)
        play(version)
        state = (p.dir / "updates/state").read_text().split()
        assert state[1] == version and state[4] == "fedcba9876543210", state
        print("ok   a program that is cut off: back to the one before, by itself", flush=True)
    p.site.stop()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("names", nargs="*")
    p.add_argument("--sh", default="")
    p.add_argument("--real", action="store_true")
    p.add_argument("--site", default="")
    p.add_argument("--game", type=Path, default=ROOT / "build-game")
    a = p.parse_args()
    cases = {n[5:]: f for n, f in globals().items() if n.startswith("case_")}
    if set(a.names) - set(cases):
        p.error(f"the cases: {', '.join(cases)}")
    tmp = Path(tempfile.mkdtemp(prefix="lr2-update-"))
    failed = 0
    try:
        for name in ("cert", "other"):
            subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-days", "2", "-subj", "/CN=goldenbrick.racing",
                            "-addext", "subjectAltName=DNS:goldenbrick.racing", "-keyout", str(tmp / ("key.pem" if name == "cert" else "x.pem")), "-out",
                            str(tmp / f"{name}.pem")], check=True, capture_output=True)
        if a.real or a.site:
            pages(tmp)
            real(tmp, "", a.game.resolve(), a.site.rstrip("/"))
            return 0

        def one(job):
            name, shell = job
            made = []

            def new(*args):
                made.append(Player(tmp, shell, *args))
                return made[-1]
            try:
                return job, cases[name](new) or ""
            except Exception:
                return job, traceback.format_exc() + "".join(f"\n--- {q.dir}: {q.told()}" for q in made[-1:]) + "\nFAILED"
            finally:
                for q in made:
                    q.site.server.server_close()
        shells = [s for s in ([a.sh] if a.sh else ["dash", "bash"]) if shutil.which(s)]
        jobs = [(n, shutil.which(s)) for n in a.names or cases for s in shells]
        with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count() or 2)) as pool:
            for (name, shell), text in pool.map(one, jobs):
                bad = text.endswith("FAILED")
                failed += bad
                print(f"{'FAIL' if bad else 'ok  '} {name} ({Path(shell).name}) {text}", flush=True)
        print(f"{len(jobs) - failed} of {len(jobs)} passed")
        return failed > 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    code = main()
    sys.stdout.flush()
    os._exit(code)  # not through OpenSSL's cleaning up, while threads of the stand-in sites may still be in it (once: "double free")
