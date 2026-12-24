#!/usr/bin/env python3
"""PLUS: the player's profile for online play (PLUS.md "The profile"), set up by scripted keys (platform/Replay.h) on the page ONLINE > YOUR RACER. After
each run the files are looked at: is what was chosen in profile.cfg, and is every byte of the saves what it was?

  python3 tools/profile_test.py [--save GameSave] [--exe FILE] [--only NAME,...] [--jobs N]

--save: a save with an adventure in it (default: the shared fixture "continue1"); it is only read. Linux build, or a Windows exe under Wine. Nothing is asked of a
room service. Needs a display (Xvfb will do) and, on Linux, Vulkan. Exit 0: all as it should be."""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port

SETTINGS_SUM, STORY, GARAGE, DRIVER, CAR = 0x7fb8, 0x7fbc, 0x94c, 0x7f6c, 0x2f4
ONLINE = "DOWN ENTER . . DOWN ENTER . . "  # from the main menu
RACER = ONLINE + "DOWN DOWN ENTER . . "  # to YOUR RACER; its first row is the name
FACE = "RIGHT . . . ENTER . . . . "  # the next of the row, taken: the character builder
OTHER_DRIVER = "DOWN ENTER . . . . . " + FACE * 4 + "ENTER . . ENTER . . . . "
SAVE = "UP UP ENTER . . DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . ."  # from the main menu: to the slot in play
BACK = "ESC . . . ESC . . . . "  # from YOUR RACER to the main menu


def summed(save):
    """with the checksum that the settings and the garage have"""
    out = bytearray(save)
    out[SETTINGS_SUM:SETTINGS_SUM + 4] = struct.pack("<I", sum(a * b for a, b in zip(out[:SETTINGS_SUM], out[1:SETTINGS_SUM])) & 0xffffffff)
    return bytes(out)


def script(text):
    """as in slots_test.py: 0.4 s for each key, "." waits as long"""
    at, keys = 8.0, []
    for word in text.split():
        if word != ".":
            keys.append(f"{at:g}:{word}")
        at = round(at + 0.4, 1)
    return keys, int((at + 2) * 30)


class Run:
    def __init__(self, a, name):
        self.a, self.bad = a, []
        self.user = Path(tempfile.mkdtemp(prefix=f"lr2profile-{name}-"))
        self.game = self.user / "Games/LEGO Racers 2"
        self.file, self.old = self.game / "profile.cfg", self.game / "profile.old"
        (self.game / "Saved Games").mkdir(parents=True)

    def put(self, **saves):
        for name, data in saves.items():
            (self.game / "Saved Games" / name.replace("_", ".")).write_bytes(data)

    def saves(self):
        return {p.name: p.read_bytes() for p in (self.game / "Saved Games").rglob("*") if p.is_file() and p.name != "LR2.cfg"}

    def profile(self):
        """{"name": ..., "driver": ..., "car" or "vehicle": ...}, "" for the first line"""
        text = self.file.read_text("latin-1") if self.file.exists() else ""
        return dict(line.partition(" ")[::2] for line in text.splitlines())

    def play(self, text, *switches, pad=False, clicks=None, touches=False, env=()):
        """touches: the saves may change"""
        before = self.saves()
        keys, frames = script(text)
        if clicks:
            keys, frames = [f"{8 + 1.3 * i:g}:MOUSE/{x}/{y}" for i, (x, y) in enumerate(clicks)], int((8 + 1.3 * len(clicks) + 2) * 30)
        wine = self.a.exe.suffix == ".exe" and sys.platform != "win32"
        there = (lambda p: "Z:" + str(p).replace("/", "\\")) if wine else str
        state = self.user / "state.txt"
        state.unlink(missing_ok=True)
        by = {"LR2_REPLAY_PAD": ",".join(keys)} if pad or clicks else {"LR2_REPLAY_KEYS": ",".join(k + "/D" for k in keys)}
        env = dict(os.environ, LR2_REPLAY=there(state), LR2_REPLAY_FRAMES=str(frames), LR2_USER_DIR=there(self.user), LR2_GFX="sdl",
                   LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", LP_NUM_THREADS="2", **by, **dict(env))
        r = subprocess.run([*(["wine"] if wine else []), str(self.a.exe.resolve()), "/windowed", "/width", "320", "/height", "240", *switches],
                           cwd=ROOT / "build-game", env=env, capture_output=True, timeout=300)
        rows = sum(1 for _ in open(state, errors="replace")) if state.exists() else 0
        self.check(rows >= frames, f"the game ran to the end ({rows} of {frames} frames, exit {r.returncode})")
        self.check(touches or self.saves() == before, "the saves are the same, byte for byte")
        self.check(not list(self.game.rglob("*.new")), "no half-written file is left")
        return self.profile()

    def check(self, good, what):
        if not good and what not in self.bad:
            self.bad.append(what)
        return good


def tests_of(one, linux):
    word = lambda x: " ".join(f"{w:x}" for w in struct.unpack("<189I", x))
    ENTRY = "ENTER . . . "  # the name's page
    OK = "UP . RIGHT RIGHT . ENTER . . "  # from a letter in its first row to the tick

    def first(t):
        """who has no profile gets one at the first visit, with the name that was in plus.cfg and the save's driver; it stays"""
        t.put(GameSave=one)
        (t.game / "plus.cfg").write_text("elo 1016\nname MIA 42\nslot 1\n")
        p = t.play(ONLINE)
        driver = " ".join(map(str, struct.unpack_from("<4i", one, DRIVER)))
        t.check(p.get("name") == "MIA 42" and p.get("driver", "")[:-2] == driver and ("car" in p) != ("vehicle" in p), f"the profile has the name and the driver: {p.get('name')}, {p.get('driver')}")
        t.check("name MIA 42" in (t.game / "plus.cfg").read_text() and "elo 1016" in (t.game / "plus.cfg").read_text(), "plus.cfg has what it had")
        t.check(t.play(ONLINE) == p, "the next visit changes nothing")

    def words(t):
        """the two words of before there were names; without any, two by chance, which stay"""
        (t.game / "plus.cfg").write_text("netname 1\n")
        t.check(t.play(ONLINE).get("name") == "TURBO FOX", "the words of plus.cfg")
        t.file.unlink()
        (t.game / "plus.cfg").unlink()
        p = t.play(ONLINE)
        t.check(re.fullmatch("[A-Z]+ [A-Z]+", p.get("name", "")) and t.play(ONLINE) == p, "two words by chance, the same the next time")

    def name(t):
        t.put(GameSave=one)
        p = t.play(RACER + ENTRY + "ENTER RIGHT ENTER . " + OK)
        t.check(p.get("name") == "AB", f"typed AB: {p.get('name')}")
        q = t.play(RACER + ENTRY + "ESC . . ESC . .")
        t.check(q == p, "the page left without a tick changes nothing")

    def driver(t):
        """another minifig, then the game is saved: as it is saved without that visit"""
        t.put(GameSave=one, GameSave_bak=one)
        was = t.play(ONLINE)
        p = t.play(RACER + OTHER_DRIVER)
        a, b = was["driver"].split(), p["driver"].split()
        t.check(all(x != y for x, y in zip(a[:4], b[:4])), f"all four parts are others: {was['driver']}, {p['driver']}")
        t.check({**p, "driver": ""} == {**was, "driver": ""}, "the rest is as it was")
        t.check(t.play(RACER + "DOWN ENTER . . . . . ENTER . . . ENTER . . . ENTER . . . ENTER . . . ENTER . . ENTER . . .") == p, "the builder begins with him")
        t.play(RACER + OTHER_DRIVER + BACK + SAVE, touches=True)
        visited = t.saves()["GameSave"]
        t.check(t.profile()["driver"] != p["driver"], "he was changed again before saving")
        t.put(GameSave=one)
        t.play(SAVE, touches=True)
        t.check(t.saves()["GameSave"] == visited, "SAVE GAME writes the same with and without the visit")
        t.check(struct.unpack_from("<4i", visited, DRIVER) == struct.unpack_from("<4i", one, DRIVER), "the save has its own minifig")

    def car(t):
        """a prebuilt car of another world"""
        t.put(GameSave=one)
        for i in range(2):
            was = t.play(ONLINE)
            p = t.play(RACER + "DOWN DOWN ENTER . . . DOWN . ENTER . . . . . RIGHT . . . . ENTER . . . . ENTER . . . .")
            t.check(p != was and {**p, "car": "", "vehicle": ""} == {**was, "car": "", "vehicle": ""}, "another car, and nothing else is")

    def vehicle(t):
        """one of PLUS: kept by its title"""
        t.file.write_text("racer 1\nname OWL\ndriver 48 48 48 48 0\nvehicle SHUTTLE\n")
        p = t.play(RACER + "DOWN DOWN ENTER . . . ENTER . . . . . RIGHT . . . . ENTER . . . . ENTER . . . .")
        t.check(p.get("vehicle") not in (None, "SHUTTLE") and "car" not in p, f"the next one: {p.get('vehicle')}")

    def own(t):
        """a car of the garage is a copy: it is still there without the save, and is offered beside its world's cars"""
        t.file.write_text("racer 1\nname OWL\ndriver 48 48 48 48 0\nvehicle SHUTTLE\n")
        for _ in range(3):  # a car of a world, for its bricks
            p = t.play(RACER + "DOWN DOWN ENTER . . . DOWN . ENTER . . . . . RIGHT . . . . ENTER . . . . ENTER . . . .")
            if "car" in p:
                break
        world, *words = p["car"].split()
        car = bytearray(struct.pack("<189I", *(int(w, 16) for w in words)))
        struct.pack_into("<f", car, 0x28, struct.unpack_from("<f", car, 0x28)[0] + 0.4)  # its first brick stands higher: nobody else's
        built, at = bytearray(one), GARAGE + int(world) * 8 * CAR
        built[at:at + CAR] = car
        t.put(GameSave=summed(built))
        # the world's row is selected; the garage stands before its first car
        for _ in range(12):
            p = t.play(RACER + "DOWN DOWN ENTER . . . ENTER . . . . . LEFT . . . . ENTER . . . . ENTER . . . .")
            if p.get("car", "").split()[1:] == word(bytes(car)).split():
                break
        t.check(p.get("car") == f"{world} {word(bytes(car))}", "the car that was built is the profile's")
        (t.game / "Saved Games/GameSave").unlink()
        t.check(t.play(ONLINE) == p, "the save is deleted, the car stays")
        q = t.play(RACER + "DOWN DOWN ENTER . . . ENTER . . . . . ENTER . . . . ENTER . . . .")
        t.check(q == p, "it is the one offered first, and taken again")
        q = t.play(RACER + "DOWN DOWN ENTER . . . ENTER . . . . . RIGHT . . . . LEFT . . . . ENTER . . . . ENTER . . . .")
        t.check(q == p, "it stands beside the others")
        q = t.play(RACER + "DOWN DOWN ENTER . . . ENTER . . . . . RIGHT . . . . ENTER . . . . ENTER . . . .")
        t.check(q != p and "car" in q, "another one takes its place")

    def damaged(t):
        """files that are none, or not wholly: no crash, nothing is written until something is chosen, and then the old one is put aside"""
        t.put(GameSave=one)
        good = "racer 1\nname OWL\ndriver 49 49 49 49 1\nvehicle SHUTTLE\n"
        bricks = "0 " + " ".join(["7fc00000"] * 189)
        cases = {
            "empty": (b"", 0), "noise": (bytes(range(256)) * 40, 0), "later": (good.replace("racer 1", "racer 2").encode(), 0), "long": (b"racer 1\n" + b"name X\n" * 4000, 0),
            "no car": (b"racer 1\nname OWL\ndriver 49 49 49 49 1\n", 1), "driver": (good.replace("49 49 49 49 1", "99999 -5 2147483648 49 7").encode(), 1),
            "bricks": (good.replace("vehicle SHUTTLE", "car " + bricks).encode(), 1), "cut": (good.replace("vehicle SHUTTLE", "car 2 14 13").encode(), 1),
            "title": (good.replace("SHUTTLE", "%s%n%s%n").encode(), 1), "world": (good.replace("vehicle SHUTTLE", "car 7 " + bricks[2:]).encode(), 1),
        }
        for what, (data, named) in cases.items():
            t.file.write_bytes(data)
            t.play(ONLINE)
            t.check(t.file.read_bytes() == data and not t.old.exists(), f"{what}: looking changes nothing")
        for what in "later", "bricks":
            data, named = cases[what]
            t.old.unlink(missing_ok=True)
            t.file.write_bytes(data)
            p = t.play(RACER + ENTRY + ("" if named else "ENTER . ") + (OK if not named else "LEFT ENTER RIGHT ENTER . ."))  # OWL: one letter less
            t.check(p.get("") is None and "racer" in p and p["racer"] == "1" and p.get("name") == ("OW" if named else "A") and "driver" in p, f"{what}: a good one is written: {p.get('name')}")
            t.check(t.old.exists() and t.old.read_bytes() == data, f"{what}: the old one is put aside")
            t.check(not named or p.get("driver") == "49 49 49 49 1", f"{what}: what was good in it is kept")

    def disk(t):
        """nothing can be written: the visit goes on, and nothing is broken"""
        t.put(GameSave=one)
        t.play(ONLINE, env={"LR2_SAVE_FAIL": "1"})
        t.check(not t.file.exists(), "no profile")
        t.play(ONLINE)
        was = t.file.read_bytes()
        t.play(RACER + ENTRY + "ENTER . " + OK, env={"LR2_SAVE_FAIL": "1"})
        t.check(t.file.read_bytes() == was, "the one that was there stays")

    def pad(t):
        t.put(GameSave=one)
        p = t.play((RACER + ENTRY + "ENTER RIGHT ENTER . " + OK + OTHER_DRIVER).replace("ENTER", "A"), pad=True)
        t.check(p.get("name") == "AB" and p.get("driver", "").split()[:4] != list(map(str, struct.unpack_from("<4i", one, DRIVER))), "name and driver by gamepad")

    def mouse(t):
        """the name's letters and its tick"""
        t.put(GameSave=one)
        was = t.play(ONLINE)
        p = t.play("", clicks=[(.7, .473), (.5, .48), (.5, .677), (.5, .21), (.289, .36), (.289, .36), (.755, .61)])
        t.check(p.get("name") == "AA" and p.get("driver") == was.get("driver"), f"typed AA with the mouse: {p.get('name')}")

    def alone(t):
        """no profile without a visit: a race against the computer, split screen, and the original's mode"""
        t.put(GameSave=one)
        t.play("ENTER . . DOWN ENTER . . . ESC . . ESC . . DOWN ENTER . . ENTER . . . .")
        t.play("DOWN ENTER . . . ESC . .", "/stretch")
        t.check(not t.file.exists() and not t.old.exists(), "no profile was made")

    def room(t):
        """two in a room of this computer (netplay_test.py), and a third with a damaged profile: each drives as his profile says, on all screens"""
        files = [t.user / f"{i}.cfg" for i in range(3)]
        files[0].write_text("racer 1\nname OWL\ndriver 49 50 51 52 1\nvehicle SHUTTLE\n")
        files[1].write_text("racer 1\nname FOX\ndriver 50 51 52 53 0\nvehicle BERG\n")
        files[2].write_text("racer 1\nname %n\ndriver 51 49 49 49 1\nvehicle NONE\n")
        r = subprocess.run([sys.executable, str(ROOT / "tools/netplay_test.py"), "--name", "prof", "--port", "49681", "--sides", "linux,linux,linux", "--players", "3",
                            "--ticks", "300", "--profiles", ",".join(map(str, files))], capture_output=True, text=True, timeout=200)
        t.check(r.returncode == 0, f"the race is driven: {r.stdout[-300:]}")
        seen = []
        for role in "host", "join", "join2":
            log = (ROOT / "build-port/runs" / f"net-prof{role}" / "netplay.log").read_text(errors="replace")
            seen.append(sorted(re.sub(r" \(me\)", "", line) for line in re.findall(r"player \d.*, grid.*legs \d+", log)))
        want = ["head 49 face 50 torso 51 legs 52", "head 50 face 51 torso 52 legs 53", "head 51 face 49 torso 49 legs 49"]
        t.check(seen[0] == seen[1] == seen[2] and sorted(line[line.index("head"):] for line in seen[0]) == want, f"the drivers of the three profiles: {seen}")

    return [first, words, name, driver, car, vehicle, own, damaged, disk, pad, mouse, alone] + ([room] if linux else [])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--save", type=Path)
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--only", type=lambda s: s.split(","))
    p.add_argument("--jobs", type=int, help="runs at once (default 6; one under Wine, where games on one display disturb each other)")
    a = p.parse_args()
    a.save = a.save or Path(port.config()["shared"]) / "build-hook/rtsaves/continue1/GameSave"
    tests = [t for t in tests_of(a.save.read_bytes(), a.exe.suffix != ".exe") if not a.only or t.__name__ in a.only]

    def one_test(test):
        t = Run(a, test.__name__)
        try:
            test(t)
        except (KeyError, FileNotFoundError, subprocess.TimeoutExpired) as e:
            t.bad.append(f"{type(e).__name__} {e}")
        print(f"{test.__name__:9}" + ("pass" if not t.bad else "FAIL: NOT " + "; NOT ".join(t.bad)), flush=True)
        shutil.rmtree(t.user, ignore_errors=True)
        return bool(t.bad)

    with ThreadPoolExecutor(a.jobs or (1 if a.exe.suffix == ".exe" and sys.platform != "win32" else 6)) as pool:
        failed = [bad for bad in pool.map(one_test, tests) if bad]
    print("all pass" if not failed else f"{len(failed)} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
