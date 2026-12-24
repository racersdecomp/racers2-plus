#!/usr/bin/env python3
"""The Linux package in Steam's library (LINUX.md "Steam's library"): add-to-steam.sh against made-up Steam folders.

  python3 tools/steam_test.py [NAME...] [--game DIR]     every case, or those named; about half a minute. --game: with the game's own pictures too
  python3 tools/steam_test.py --launcher --game DIR      also the launcher's page, by scripted pad (needs a display, Xvfb will do). LR2_PICTURES=DIR
                                                         keeps its pictures

It takes the package of "tools/linux.py package". Every run has a home folder of its own; the real one, and a real Steam, are never looked at.
"Steam running" is a copy of sleep with that name. shortcuts.vdf is made and read here by code of its own, not by the program's.
Not tested: Steam itself.
"""
import argparse
import concurrent.futures
import hashlib
import os
import random
import resource
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import traceback
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACKAGE = ROOT / "build-linux/lr2-plus-linux"
NAME = "LEGO Racers 2 Plus"
SIZES = {"p": (600, 900), "": (920, 430), "_hero": (1920, 620), "_logo": (960, 350), "_icon": (256, 256)}


# --- shortcuts.vdf: a list of (kind, name, value)
def pack(things):
    out = b""
    for kind, name, value in things:
        out += bytes([kind]) + name + b"\0"
        out += pack(value) + b"\b" if kind == 0 else value + b"\0" if kind == 1 else value
    return out


def unpack(data, at=0):
    out = []
    while data[at] != 8:
        kind, end = data[at], data.index(0, at + 1)
        name, at = data[at + 1:end], end + 1
        if kind == 0:
            value, at = unpack(data, at)
        elif kind == 1:
            end = data.index(0, at)
            value, at = data[at:end], end + 1
        else:
            size = {2: 4, 3: 4, 7: 8}[kind]
            value, at = data[at:at + size], at + size
        out.append((kind, name, value))
    return out, at + 1


def whole(entries, first=0):
    return pack([(0, b"shortcuts", [(0, str(i + first).encode(), e) for i, e in enumerate(entries)])]) + b"\b"


def entries(data):
    top, end = unpack(data)
    assert end == len(data) and len(top) == 1 and top[0][1] == b"shortcuts", (end, len(data))
    assert [int(n) for _, n, _ in top[0][2]] == list(range(len(top[0][2]))), "not 0, 1, 2 ..."
    return [e for _, _, e in top[0][2]]


def number(n):
    return struct.pack("<I", n)


def entry(name, exe, appid=0x9abcdef0, options=b"", tags=(b"favorite",), **more):
    """As Steam writes one now"""
    e = [(2, b"appid", number(appid)), (1, b"AppName", name), (1, b"Exe", exe), (1, b"StartDir", b'"/home/deck/"'), (1, b"icon", b""),
         (1, b"ShortcutPath", b""), (1, b"LaunchOptions", options), (2, b"IsHidden", number(0)), (2, b"AllowDesktopConfig", number(1)),
         (2, b"AllowOverlay", number(1)), (2, b"OpenVR", number(0)), (2, b"Devkit", number(0)), (1, b"DevkitGameID", b""),
         (2, b"DevkitOverrideAppID", number(0)), (2, b"LastPlayTime", number(1766500000)), (1, b"FlatpakAppID", b""),
         (0, b"tags", [(1, str(i).encode(), t) for i, t in enumerate(tags)])]
    return [(k, n, more.get(n.decode(), v)) for k, n, v in e]


OTHERS = [
    entry("Pokémon – Émeraude ★".encode(), b'"/usr/bin/flatpak"', 0x80000001, b'run org.libretro.RetroArch "a b" %command%', (b"favorite", b"Rom\xe9")),
    # years ago: other names, no number, no strings where there are some now
    [(1, b"appname", b"Old Thing"), (1, b"exe", b'"C:\\Games\\old.exe" -x'), (1, b"StartDir", b""), (1, b"icon", b""), (0, b"tags", [])],
    entry(b"", b"", 0xffffffff, tags=()),
    # what other programs put there
    entry(b"Tool", b"/opt/tool/run", 0x90000000) + [(3, b"scale", struct.pack("<f", 1.5)), (7, b"big", b"\b\0\b\0\b\b\0\0"), (0, b"deep", [(0, b"er", [(1, b"\x08x", b"\x08")])])],
    entry(b"A" * 3000, b'"/home/deck/lr2-plus-linux-old/lr2.sh"', 0x88888888),
]


def value(e, name):
    return next((v for _, n, v in e if n.lower() == name.lower()), None)


def png(path):
    """-> width, height, our remark; checks every sum in it"""
    data, at, remark, picture = path.read_bytes(), 8, None, b""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        body = data[at + 8:at + 8 + size]
        assert zlib.crc32(kind + body) == struct.unpack_from(">I", data, at + 8 + size)[0], (path, kind)
        if kind == b"IHDR":
            width, height, depth, colours = struct.unpack_from(">IIBB", body)
        remark = body if kind == b"tEXt" else remark
        picture += body if kind == b"IDAT" else b""
        at += size + 12
    assert len(zlib.decompress(picture)) == height * (1 + width * {2: 3, 6: 4}[colours])
    return width, height, remark


class Deck:
    """A home folder with the package and a Steam that one person has signed in to"""
    fakes = []  # every one's

    def __init__(self, tmp, shell, game=None, steam=".local/share/Steam", where="lr2-plus-linux"):
        self.home = Path(tempfile.mkdtemp(dir=tmp)) / "home"
        self.shell, self.game, self.fake = shell, game, []
        self.dir = self.home / where
        shutil.copytree(tmp / "package", self.dir, copy_function=os.link)  # nothing writes into these files
        self.config = self.user(steam) if steam else None

    def user(self, steam, ident="12345678"):
        d = self.home / steam / "userdata" / ident / "config"
        d.mkdir(parents=True)
        (d / "localconfig.vdf").write_text("not ours\n")
        return d

    @property
    def vdf(self):
        return self.config / "shortcuts.vdf"

    @property
    def target(self):
        return f'"{self.dir}/lr2.sh"'.encode()

    def env(self, **more):
        env = {k: v for k, v in os.environ.items() if k in ("PATH", "LANG", "XDG_RUNTIME_DIR", "DBUS_SESSION_BUS_ADDRESS")}
        env |= {"HOME": str(self.home)}  # and no display
        if self.game:
            env["LR2_GAME_DIR"] = str(self.game)
        return env | more

    def run(self, *args, want=0, script=None, **more):
        p = subprocess.run([self.shell, str(script or self.dir / "add-to-steam.sh"), *args], env=self.env(), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                           timeout=60, **more)
        assert want is None or p.returncode == want, (args, p.returncode, p.stdout)
        return p.stdout

    def steam(self):
        """Something that is called as Steam's main program is"""
        d = Path(tempfile.mkdtemp(dir=self.home.parent))
        shutil.copy2(shutil.which("sleep"), d / "steam")
        p = subprocess.Popen([str(d / "steam"), "300"])
        self.fake.append(p)
        self.fakes.append(p)
        while Path(f"/proc/{p.pid}/comm").read_text() != "steam\n":
            time.sleep(0.01)
        return p

    def stop(self):
        for p in self.fake:
            p.kill()
            p.wait()

    def tree(self):
        return {str(f.relative_to(self.home)): (hashlib.sha256(f.read_bytes()).digest(), f.stat().st_mtime_ns) for f in self.home.rglob("*") if f.is_file()}

    def ours(self, config=None):
        found = [e for e in entries(((config or self.config) / "shortcuts.vdf").read_bytes()) if value(e, b"AppName") == NAME.encode()]
        assert len(found) == 1, found
        return found[0]

    def pictures(self, plain, config=None, but=()):
        config = config or self.config
        ident = struct.unpack("<I", value(self.ours(config), b"appid"))[0]
        assert ident >> 31
        for suffix, size in SIZES.items():
            if suffix not in but:
                width, height, remark = png(config / f"grid/{ident}{suffix}.png")
                assert (width, height) == size and (b"without" in remark) == plain, (suffix, width, height, remark)
        assert value(self.ours(config), b"icon") == f"{config}/grid/{ident}_icon.png".encode()
        return ident

    def backups(self, config=None):
        return sorted((config or self.config).glob("shortcuts.vdf.before-lr2-*"))

    def clean(self):
        assert not [f for f in self.home.rglob("*") if f.name.endswith((".new", ".lr2-new"))], "left behind"


def case_first_one(new):
    d = new()
    said = d.run()
    e = d.ours()
    assert value(e, b"Exe") == d.target and value(e, b"StartDir") == f'"{d.dir}/"'.encode() and value(e, b"LaunchOptions") == b""
    assert [(k, n) for k, n, _ in e] == [(k, n) for k, n, _ in entry(b"", b"")], "not the fields that Steam writes"
    assert value(e, b"appid") == number(zlib.crc32(d.target + NAME.encode()) | 1 << 31)
    d.pictures(plain=not d.game)
    assert not d.backups() and "Done" in said
    d.clean()
    before = d.tree()
    assert "already" in d.run() and d.tree() == before, "a second time changed something"


def case_among_others(new):
    for first in (0, 1):  # Steam once began with 1
        d = new()
        old = whole(OTHERS, first)
        d.vdf.write_bytes(old)
        d.vdf.chmod(0o600)
        d.run()
        now = d.vdf.read_bytes()
        assert now.startswith(old[:-2]) and now[-2:] == b"\b\b", "the others are not as they were, byte for byte"
        assert d.vdf.stat().st_mode & 0o777 == 0o600
        assert [b.read_bytes() for b in d.backups()] == [old]
        if not first:
            d.pictures(plain=not d.game)
        d.run("--remove")
        assert d.vdf.read_bytes() == old and not list((d.config / "grid").iterdir())
        assert "not in Steam" in d.run("--remove")
    d = new()
    d.vdf.write_bytes(b"")
    d.run()
    d.pictures(plain=not d.game)


def case_the_one_that_is_there(new):
    """By hand before, as README.txt said it: with options, playing time and tags"""
    for exe in ("{0}/lr2.sh", '"{0}/lr2.sh"', '"{1}/lr2.sh"'):
        d = new()
        (d.home / "link").symlink_to(d.dir)
        mine = entry(b"lr2.sh", exe.format(d.dir, d.home / "link").encode(), 0xc0000001, b"/tour /skipintro", (b"favorite", b"Racing"))
        old = whole([*OTHERS[:2], mine, *OTHERS[2:]])
        d.vdf.write_bytes(old)
        (d.config / "grid").mkdir()
        (d.config / "grid/3221225473p.jpg").write_bytes(b"the player's own")
        (d.config / "grid/3221225473_hero.png").write_bytes(b"\x89PNG and the player's own" * 20)
        said = d.run()
        now = entries(d.vdf.read_bytes())
        want = [(k, n, NAME.encode() if n == b"AppName" else f"{d.config}/grid/3221225473_icon.png".encode() if n == b"icon" else v) for k, n, v in mine]
        assert now == [*OTHERS[:2], want, *OTHERS[2:]], "more than the name and the icon has changed"
        d.pictures(plain=not d.game, but=("p", "_hero"))
        assert not (d.config / "grid/3221225473p.png").exists() and "2 pictures of your own stay" in said
        d.run("--remove")
        assert d.vdf.read_bytes() == whole(OTHERS)
        assert sorted(f.name for f in (d.config / "grid").iterdir()) == ["3221225473_hero.png", "3221225473p.jpg"]
        assert len(d.backups()) == 2


def case_old_kind_of_entry(new):
    d = new()
    mine = [(1, b"appname", b"lr2.sh"), (1, b"exe", d.target), (1, b"LaunchOptions", b"/windowed"), (0, b"tags", [])]
    d.vdf.write_bytes(whole([OTHERS[1], mine]))
    d.run()
    e = entries(d.vdf.read_bytes())
    assert e[0] == OTHERS[1] and value(e[1], b"LaunchOptions") == b"/windowed" and len(e) == 2
    assert value(e[1], b"appid") == number(zlib.crc32(d.target + b"lr2.sh") | 1 << 31), "not the number that Steam worked out for it"
    d.pictures(plain=not d.game)


def case_two_of_them(new):
    """A second one, made on purpose, stays; and without one of our name nothing is removed"""
    d = new()
    tour = entry(b"Racers: Tour", d.target, 0xa0000001, b"/tour")
    d.vdf.write_bytes(whole([tour, entry(b"lr2.sh", d.target, 0xa0000002)]))
    old = d.vdf.read_bytes()
    d.run("--remove")
    assert d.vdf.read_bytes() == old
    d.run()
    e = entries(d.vdf.read_bytes())
    assert len(e) == 2 and e[0] == tour and value(e[1], b"AppName") == NAME.encode()
    d.run("--remove")
    assert entries(d.vdf.read_bytes()) == [tour]


def case_all_steams(new):
    d = new()
    steam = d.home / ".local/share/Steam"
    (d.home / ".steam").mkdir()
    (d.home / ".steam/steam").symlink_to(steam)
    (d.home / ".steam/root").symlink_to(steam)
    second = d.user(".local/share/Steam", "87654321")
    boxed = d.user(".var/app/com.valvesoftware.Steam/.local/share/Steam", "12345678")
    nobody = [d.user(".local/share/Steam", n) for n in ("0", "ac", "anonymous")]
    (steam / "userdata/555").mkdir()
    (second / "shortcuts.vdf").write_bytes(whole(OTHERS))
    said = d.run()
    for config in (d.config, second, boxed):
        d.pictures(plain=not d.game, config=config)
    assert entries((second / "shortcuts.vdf").read_bytes())[:-1] == OTHERS
    assert not any((n / "shortcuts.vdf").exists() for n in nobody) and "flatpak override" in said
    # One that is damaged does not keep the others from theirs.
    (second / "shortcuts.vdf").write_bytes(b"\0shortcuts\0\0000\0")
    (boxed / "shortcuts.vdf").unlink()
    assert "damaged" in d.run(want=1)
    assert (second / "shortcuts.vdf").read_bytes() == b"\0shortcuts\0\0000\0"
    d.pictures(plain=not d.game, config=boxed)


def case_no_steam(new):
    d = new(steam=None)
    d.run(want=2)
    (d.home / ".steam/steam").mkdir(parents=True)
    d.run(want=2)
    d.run("--what", want=4)


def case_dry_run(new):
    d = new()
    d.vdf.write_bytes(whole(OTHERS))
    before = d.tree()
    said = d.run("--dry-run")
    assert "is added" in said and "nothing was changed" in said and d.tree() == before and not (d.config / "grid").exists()
    d.run()
    before = d.tree()
    assert "is removed" in d.run("--dry-run", "--remove") and d.tree() == before
    assert "Nothing to do" in d.run("--dry-run")


def case_steam_runs(new):
    d = new()
    d.vdf.write_bytes(whole(OTHERS))
    steam = d.steam()
    before = d.tree()
    assert "Switch to Desktop" in d.run(want=3) and d.tree() == before
    assert "Steam is running" in d.run("--dry-run") and d.tree() == before
    # It waits, and takes what Steam has written at its very end.
    p = subprocess.Popen([d.shell, str(d.dir / "add-to-steam.sh"), "--wait"], env=d.env(), stdout=subprocess.PIPE, text=True)
    time.sleep(1.5)
    assert p.poll() is None and d.tree() == before
    last = whole([entry(b"added at the last moment", b"/x"), *OTHERS])
    d.vdf.write_bytes(last)
    steam.kill()
    steam.wait()
    said = p.communicate(timeout=20)[0]
    assert p.returncode == 0 and "Done" in said, said
    assert d.vdf.read_bytes().startswith(last[:-2])
    d.pictures(plain=not d.game)
    d.steam()
    assert "already" in d.run(), "there is nothing to change: Steam may run"


def case_later(new):
    if subprocess.run(["systemctl", "--user", "show-environment"], capture_output=True).returncode:
        return "no systemd for users here"
    if subprocess.run(["systemctl", "--user", "--quiet", "is-active", "lr2-add-to-steam.service"]).returncode == 0:
        return "somebody's lr2-add-to-steam is running"
    d = new(where="lr2 plus $HOME ${x} %h")
    steam = d.steam()
    log = d.dir / "add-to-steam.log"
    try:
        d.run("--later")
        d.run("--later")  # takes the first one's place
        time.sleep(1)
        assert not d.vdf.exists() and "Waiting" in log.read_text(), log.read_text()
        steam.kill()
        steam.wait()
        end = time.monotonic() + 15
        while "Done" not in log.read_text():
            assert time.monotonic() < end, log.read_text()
            time.sleep(0.05)
        d.pictures(plain=not d.game)
    finally:
        subprocess.run(["systemctl", "--user", "stop", "lr2-add-to-steam.service"], capture_output=True)


def case_damaged(new):
    """Cut off anywhere, or with wrong bytes: it is left alone, or understood and everything else kept"""
    d = new()
    good = whole([OTHERS[0], entry(b"lr2.sh", d.target, 0xc0000001), OTHERS[3]])
    r = random.Random(396)
    env = d.env()
    files = [good[:n] for n in sorted({1, 5, 10, 11, 12, len(good) - 1, *(r.randrange(1, len(good)) for _ in range(25))})]
    files += [good + b"\0", good + b"\b", good[:-1], b"\0shortcutz" + good[10:], b"shortcuts\n{\n}\n", b"\0shortcuts\0" + b"\0a\0" * 5000]
    for _ in range(60):
        f = bytearray(good)
        for _ in range(r.randrange(1, 4)):
            f[r.randrange(len(f))] = r.choice((0, 1, 2, 8, 255, r.randrange(256)))
        files.append(bytes(f))
    left = 0
    for data in files:
        d.vdf.write_bytes(data)
        p = subprocess.run([str(d.dir / "LEGORacers2"), "/steamshortcut"], env=env | {"LR2_INSTALL": str(d.dir)}, capture_output=True, text=True, timeout=20)
        assert p.returncode in (0, 1), (p.returncode, p.stdout, data)
        if p.returncode:
            left += 1
            assert d.vdf.read_bytes() == data, "a damaged file was changed"
        else:
            kinds = [e for _, _, e in unpack(data)[0][0][2]]
            now = [e for _, _, e in unpack(d.vdf.read_bytes())[0][0][2]]
            assert sum(e not in now for e in kinds) <= 1 and any(value(e, b"AppName") == NAME.encode() for e in now), data
        for b in d.backups():
            b.unlink()
    assert left > 30, left
    d.clean()


def case_disk(new):
    """Rights, a full disk, and broken off at any moment"""
    old = whole(OTHERS * 40)
    d = new()
    d.vdf.write_bytes(old)
    d.config.chmod(0o500)
    said = d.run(want=1)
    d.config.chmod(0o700)
    assert "Nothing is changed" in said and d.vdf.read_bytes() == old
    for ignored in (True, False):  # no file may get larger than this: an error, or the end of the program in the middle of writing
        d = new()
        d.vdf.write_bytes(old)

        def limit():
            resource.setrlimit(resource.RLIMIT_FSIZE, (20000, 20000))
            signal.signal(signal.SIGXFSZ, signal.SIG_IGN if ignored else signal.SIG_DFL)
        p = subprocess.run([str(d.dir / "LEGORacers2"), "/steamshortcut"], env=d.env(LR2_INSTALL=str(d.dir)), preexec_fn=limit, capture_output=True, timeout=20)
        assert p.returncode == (1 if ignored else -signal.SIGXFSZ) and d.vdf.read_bytes() == old, p
        if ignored:
            assert not d.backups()
            d.clean()
        d.run()
        assert d.vdf.read_bytes().startswith(old[:-2])
        d.clean()
    r = random.Random(1)
    d = new()
    done = 0
    for _ in range(40):
        for b in d.backups():
            b.unlink()
        d.vdf.write_bytes(old)
        p = subprocess.Popen([str(d.dir / "LEGORacers2"), "/steamshortcut"], env=d.env(LR2_INSTALL=str(d.dir)), stdout=subprocess.PIPE)
        p.stdout.readline()  # it is at it now
        time.sleep(r.random() * 0.03)
        p.kill()
        p.communicate()
        now = d.vdf.read_bytes()
        assert now == old or (now.startswith(old[:-2]) and len(entries(now)) == len(OTHERS) * 40 + 1)
        done += now != old
    d.run()
    d.pictures(plain=not d.game)
    d.clean()
    return f"{done} of 40 were done before the end came"


def case_versions(new):
    """After an update the script beside lr2.sh runs the new version's; a program that cannot do it is not started"""
    d = new()
    ident = (d.dir / "BUILD").read_text().split()[0]
    other = d.dir / "updates" / ident
    shutil.copytree(PACKAGE, other)
    os.unlink(d.dir / "LEGORacers2")
    (d.dir / "LEGORacers2").write_text("#!/bin/sh\necho the launcher opens; exit 9\n")
    (d.dir / "LEGORacers2").chmod(0o755)
    assert "cannot do this" in d.run(want=4)
    (d.dir / "updates/state").write_text(f"0123456789abcdef {ident} 0123456789abcdef ok -\n")
    d.run()
    assert value(d.ours(), b"Exe") == d.target
    assert "already" in d.run(script=other / "add-to-steam.sh")
    # play.sh of an update puts it beside lr2.sh when it is not there yet.
    (d.dir / "add-to-steam.sh").unlink()
    subprocess.run([d.shell, str(other / "play.sh"), "/steamshortcut:dry"], env=d.env(LR2_INSTALL=str(d.dir)), timeout=20, check=True)
    assert "already" in d.run()


def case_pictures(new):
    d = new()
    d.run("--pictures", "my pictures", cwd=d.home)
    assert sorted(f.name for f in (d.home / "my pictures").iterdir()) == ["capsule.png", "hero.png", "icon.png", "logo.png", "wide.png"]
    # Files of the game that are cut off, or damaged: plain pictures, and no crash
    if not d.game:
        return "damaged game files: only with --game"
    r = random.Random(2)
    bad = d.home / "bad"
    bad.mkdir()
    for name in ("COMPRESS.INF", "FILELIST.INF", "GAMEDATA.GTC"):
        shutil.copy2(d.game / name, bad / name.lower())
    good = {f: f.read_bytes()[:900000] for f in bad.glob("*.inf")}
    d.game = bad
    plain = 0
    for i in range(24):
        for f, data in good.items():
            data = bytearray(data)
            for _ in range(i * 40):
                data[r.randrange(len(data))] = r.randrange(256)
            f.write_bytes(data)
        with open(bad / "gamedata.gtc", "r+b") as f:
            for _ in range(i * 50):
                f.seek(r.randrange(f.seek(0, 2)))
                f.write(r.randbytes(4))
        plain += "plain" in d.run("--pictures", str(d.home / "p")).lower()
    with open(bad / "gamedata.gtc", "r+b") as f:
        f.truncate(3000000)
    assert "Plain" in d.run("--pictures", str(d.home / "p")) and plain
    return f"{plain} of 24 damaged ones gave plain pictures"


CASES = {n[5:]: f for n, f in globals().items() if n.startswith("case_")}


def launcher(tmp, game):
    """The page itself. The pad walks through it; Home: PLAY, files, settings, online, Steam, quit."""
    if "DISPLAY" not in os.environ:
        sys.exit("--launcher needs a display")
    pictures = os.environ.get("LR2_PICTURES")
    here = Path(tempfile.mkdtemp(dir=tmp))

    def press(keys, at=1.0, gap=0.3):
        return ",".join(f"{at + i * gap:.2f}:{k}:60" for i, k in enumerate(keys))

    def run(d, keys, frames=None, has=True):
        frames = frames or int((1 + len(keys) * 0.3) * 30) + 45
        out = Path(tempfile.mkdtemp(dir=here))
        env = d.env(LR2_INSTALL=str(d.dir), DISPLAY=os.environ["DISPLAY"], LR2_REPLAY=str(out / "state.txt"), LR2_REPLAY_PADS="deck", LR2_REPLAY_PAD=press(keys),
                    LR2_REPLAY_FRAMES=str(frames), LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", LR2_FRAMEDUMP=str(frames - 5), LR2_FRAMEDUMP_DIR=str(out))
        env.pop("LR2_GAME_DIR", None)
        if has:
            env["LR2_GAME_DIR"] = str(game)
        p = subprocess.run([str(d.dir / "LEGORacers2"), "/setup", "/windowed"], env=env, capture_output=True, text=True, timeout=60)
        assert p.returncode == 0, (p.returncode, p.stderr[-800:])
        return next(out.glob("setup-*.bmp")), p.stderr

    def keep(picture, name):
        if pictures:
            Path(pictures).mkdir(parents=True, exist_ok=True)
            shutil.copy2(picture, Path(pictures) / f"{name}.bmp")

    down = ["DOWN"] * 4
    d = Deck(tmp, "sh")
    d.vdf.write_bytes(whole(OTHERS))
    keep(run(d, down)[0], "1-home")
    keep(run(d, [*down, "A"])[0], "2-page")
    assert d.vdf.read_bytes() == whole(OTHERS)
    keep(run(d, [*down, "A", "A"])[0], "3-done")
    d.pictures(plain=False)
    keep(run(d, down)[0], "4-home-after")
    run(d, [*down, "A", "DOWN", "A"])
    assert d.vdf.read_bytes() == whole(OTHERS)
    print("ok   launcher: added and removed by pad", flush=True)
    steam = d.steam()
    if subprocess.run(["systemctl", "--user", "show-environment"], capture_output=True).returncode == 0:
        try:
            keep(run(d, [*down, "A", "A"])[0], "5-steam-runs")
            assert d.vdf.read_bytes() == whole(OTHERS)
            steam.kill()
            steam.wait()
            end = time.monotonic() + 15
            while "Done" not in (d.dir / "add-to-steam.log").read_text():
                assert time.monotonic() < end
                time.sleep(0.1)
            d.pictures(plain=False)
        finally:
            subprocess.run(["systemctl", "--user", "stop", "lr2-add-to-steam.service"], capture_output=True)
        print("ok   launcher: Steam runs, so it is done when that closes, after the launcher has ended", flush=True)
    d.stop()
    # Before the game's files are set up: Home has one row less. Then they are, in the launcher, and the pictures become the game's.
    d = Deck(tmp, "sh")
    d.run()
    d.pictures(plain=True)
    (d.home / "Downloads/racers").mkdir(parents=True)
    for f in game.resolve().iterdir():
        if f.is_dir() or f.suffix.lower() in (".inf", ".gtc"):
            (d.home / "Downloads/racers" / f.name).symlink_to(f)
    steam = d.steam()
    old = d.vdf.read_bytes()
    pad = "1:A,4:A,5:A"  # find; the first one; use the files where they are
    out = Path(tempfile.mkdtemp(dir=here))
    env = d.env(LR2_INSTALL=str(d.dir), DISPLAY=os.environ["DISPLAY"], LR2_REPLAY=str(out / "state.txt"), LR2_REPLAY_PADS="deck", LR2_REPLAY_PAD=pad,
                LR2_REPLAY_FRAMES="260", LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", LR2_FRAMEDUMP="250", LR2_FRAMEDUMP_DIR=str(out))
    p = subprocess.run([str(d.dir / "LEGORacers2"), "/setup", "/windowed"], env=env, capture_output=True, text=True, timeout=60)
    keep(next(out.glob("setup-*.bmp")), "6-files-set-up")
    d.pictures(plain=False)
    assert p.returncode == 0 and d.vdf.read_bytes() == old
    d.stop()
    print("ok   launcher: plain pictures become the game's when its files are set up", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("names", nargs="*", metavar="NAME", help=", ".join(CASES))
    p.add_argument("--game", type=Path)
    p.add_argument("--launcher", action="store_true")
    a = p.parse_args()
    if not (PACKAGE / "add-to-steam.sh").exists():
        sys.exit("first: python3 tools/linux.py package")
    if subprocess.run(["pgrep", "-x", "-u", str(os.getuid()), "steam"], capture_output=True).returncode == 0:
        sys.exit("Steam is running on this computer: the program would see it. Not tested.")
    if a.launcher and not a.game:
        p.error("--launcher needs --game")
    tmp = Path(tempfile.mkdtemp(prefix="lr2steam"))
    failed = 0
    try:
        shutil.copytree(PACKAGE, tmp / "package")

        def one(job):
            """-> what to print, did it pass"""
            shell, game, name = job
            what, decks = f"{shell}{', the game' if game else ''}: {name}", []

            def new(**k):
                decks.append(Deck(tmp, shell, game, **k))
                return decks[-1]
            try:
                note = CASES[name](new)
                return f"ok   {what}{f' ({note})' if note else ''}", True
            except Exception:
                return f"FAIL {what}\n{traceback.format_exc()[-1800:]}", False
            finally:
                for d in decks:
                    d.stop()
                    shutil.rmtree(d.home.parent, ignore_errors=True)
        kinds = [(s, None) for s in ("dash", "bash") if shutil.which(s)] + ([("sh", a.game.resolve())] if a.game else [])
        jobs = [(s, g, n) for n in CASES for s, g in kinds if (not a.names or n in a.names) and
                (n not in ("damaged", "disk") or (s, g) == kinds[0])]  # these two start the program itself: no shell, and any pictures
        # Every program here sees a "Steam" that runs: those cases one by one, when the others are through.
        alone = [j for j in jobs if j[2] in ("steam_runs", "later")]
        jobs.sort(key=lambda j: j[2] not in ("damaged", "disk"))  # the long ones first
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            for results in (pool.map(one, [j for j in jobs if j not in alone]), map(one, alone)):
                for text, good in results:
                    failed += not good
                    print(text, flush=True)
        if a.launcher:
            launcher(tmp, a.game.resolve())
    finally:
        for fake in Deck.fakes:
            fake.kill()
        shutil.rmtree(tmp, ignore_errors=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
