#!/usr/bin/env python3
"""PLUS: the save slots (PLUS.md "Save slots"), gone through by scripted keys (platform/Replay.h) on copies of a save. After each
run the files are looked at: is what should have changed there, and is every save that was there before still somewhere?

  python3 tools/slots_test.py [--save GameSave] [--exe FILE] [--only NAME,...] [--keep DIR]

--save: a save with an adventure in it (default: the shared fixture "continue1"); it is only read. Linux build, or a Windows exe
under Wine. Needs a display (Xvfb will do) and, on Linux, Vulkan. Exit 0: all as it should be."""
import argparse
import os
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
import rt

SIZE, STORY = 0x9df0, 0x7fbc
UNLOCKS = slice(0x220, 0x7f6c)  # tracks, cars, best times, the garage
PAGE = "UP UP ENTER . . "  # from the main menu


def checksum(data):
    return sum(a * b for a, b in zip(data, data[1:])) & 0xffffffff


def without_adventure(save):
    out = bytearray(save)
    out[STORY:STORY + 4] = bytes(4)
    out[-4:] = struct.pack("<I", checksum(out[STORY:STORY + 0x1e30]))
    return bytes(out)


def story(save):
    return save[STORY:-4]


def same_story(new, was):
    """The game clears what no one reads (the bricks beyond a car's last, the tails of names); all else has to be equal."""
    a, b = story(new), story(was)
    return all(x == y or x == 0 for x, y in zip(a, b)) and a[0x1de0:] == b[0x1de0:] and len(a) == len(b)


def script(text):
    """ "UP ENTER . LEFT" -> the replay's keys, 0.4 s each from second 8 on; "." waits as long; last, the frames it takes """
    at, keys = 8.0, []
    for word in text.split():
        if word != ".":
            keys.append(f"{at:g}:{word}/D")
        at = round(at + 0.4, 1)
    return ",".join(keys), int((at + 2) * 30)


class Run:
    def __init__(self, a, name):
        self.a, self.name, self.bad = a, name, []
        self.user = Path(a.keep).resolve() / name if a.keep else Path(tempfile.mkdtemp(prefix="lr2slots"))
        shutil.rmtree(self.user, ignore_errors=True)
        self.saves = self.user / "Games/LEGO Racers 2/Saved Games"
        self.saves.mkdir(parents=True)

    def put(self, **files):
        for name, data in files.items():
            (self.saves / name.replace("_", ".")).write_bytes(data)

    def files(self):
        return {p.relative_to(self.saves).as_posix(): p.read_bytes() for p in self.saves.rglob("*") if p.is_file()}

    def last(self, slot):
        (self.saves.parent / "plus.cfg").write_text(f"slot {slot}\n")

    def play(self, text, *switches, raw=None, env=(), lost=()):
        """lost: files whose old contents may go (a backup that a newer one replaces)"""
        before = self.files()
        keys, frames = raw or script(text)
        wine = self.a.exe.suffix == ".exe" and sys.platform != "win32"
        there = (lambda p: "Z:" + str(p).replace("/", "\\")) if wine else str
        env = dict(os.environ, LR2_REPLAY=there(self.user / "state.txt"), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(frames),
                   LR2_USER_DIR=there(self.user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", **dict(env))
        r = subprocess.run([*(["wine"] if wine else []), str(self.a.exe.resolve()), "/windowed", "/width", "320", "/height", "240", *switches],
                           cwd=ROOT / "build-game", env=env, capture_output=True, timeout=900)
        rows = sum(1 for _ in open(self.user / "state.txt", errors="replace")) if (self.user / "state.txt").exists() else 0
        self.check(rows >= frames, f"the game ran to the end ({rows} of {frames} frames, exit {r.returncode})")
        after = self.files()
        for name, data in before.items():
            if name not in lost:
                self.check(data in after.values(), f"{name} as it was is still somewhere")
        self.check(not [n for n in after if n.endswith(".new")], "no half-written file is left")
        return before, after

    def check(self, good, what):
        if not good:
            self.bad.append(what)
        return good

    def same(self, before, after, *names):
        for n in names:
            self.check(before.get(n) == after.get(n), f"{n} is unchanged")


def old(files):
    return {n.split(" ")[-1].rsplit("/")[-1]: d for n, d in files.items() if n.startswith("Old saves/")}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--save", type=Path)
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--only", type=lambda s: s.split(","))
    p.add_argument("--jobs", type=int, help="runs at once (default 6; one under Wine, where games on one display disturb each other)")
    p.add_argument("--keep", help="leave each test's user folder in here (contains saves: never commit)")
    a = p.parse_args()
    a.save = a.save or Path(port.config()["shared"]) / "build-hook/rtsaves/continue1/GameSave"
    one = a.save.read_bytes()
    if len(one) != SIZE or not struct.unpack_from("<I", one, STORY)[0]:
        port.die(f"{a.save} is no save with an adventure")
    bare = without_adventure(one)

    def look(t):
        t.put(GameSave=one, GameSave_bak=bare)
        b, f = t.play(PAGE + "RIGHT RIGHT LEFT LEFT LEFT RIGHT ESC")
        t.check(b == f, "looking changes nothing")

    def copy(t):
        t.put(GameSave=one, GameSave3=bare)
        b, f = t.play(PAGE + "DOWN DOWN DOWN ENTER")
        t.same(b, f, "GameSave", "GameSave3")
        t.check(f.get("GameSave2") == one and len(f) == 3, "the copy is in slot 2")

    def copyfails(t):
        t.put(GameSave=one)
        b, f = t.play(PAGE + "DOWN DOWN DOWN ENTER", env={"LR2_SAVE_FAIL": "1"})
        t.check(b == f, "a full disk leaves all as it was")

    def delete(t):
        t.put(GameSave=one, GameSave2=bare, GameSave2_bak=one[:-1] + b"x", GameSave2_previous=bare[:-1] + b"x")
        b, f = t.play(PAGE + "RIGHT DOWN DOWN DOWN ENTER . LEFT ENTER")
        t.same(b, f, "GameSave")
        t.check(sorted(old(f)) == ["GameSave2", "GameSave2.bak", "GameSave2.previous"] and len(f) == 4, "slot 2 and its backups moved")

    def deleteno(t):
        t.put(GameSave=one, GameSave2=bare)
        b, f = t.play(PAGE + "RIGHT DOWN DOWN DOWN ENTER . ENTER . DOWN . ESC")
        t.check(b == f, "NO, the answer it opens with, deletes nothing")

    def deleteinplay(t):
        t.put(GameSave=one)
        b, f = t.play(PAGE + "UP UP ENTER . LEFT ENTER . . UP UP ENTER . . LEFT ENTER . . . ENTER . .")
        t.check(old(f) == {"GameSave": one}, "the deleted save is in Old saves")
        now = f.get("GameSave", bytes(SIZE))
        t.check(len(now) == SIZE and "GameSave" in f and not any(now[STORY:STORY + 4]), "the save made then has no adventure of the deleted one")

    def save(t):
        t.put(GameSave=one, GameSave2=bare)
        b, f = t.play(PAGE + "DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        t.same(b, f, "GameSave2")
        t.check(f.get("GameSave.bak") == one, "the first save keeps the file before it")
        t.check(same_story(f["GameSave"], one), "the adventure in it is the same")

    def savefails(t):
        t.put(GameSave=one)
        b, f = t.play(PAGE + "DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . .", env={"LR2_SAVE_FAIL": "1"})
        t.check(b == f, "a full disk leaves all as it was")

    def switch(t):
        """from slot 1 to one without an adventure, and save there"""
        t.put(GameSave=one, GameSave2=bare)
        b, f = t.play(PAGE + "RIGHT DOWN ENTER . . LEFT ENTER . . . ENTER . . . DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        t.same(b, f, "GameSave")
        t.check(f.get("GameSave2.bak") == bare, "slot 2 was saved")
        t.check(not any(f["GameSave2"][STORY:STORY + 4]), "slot 1's adventure did not come along")
        t.check((t.saves.parent / "plus.cfg").read_text() == "slot 2\n", "slot 2 is the one for the next start")

    def nextstart(t):
        t.put(GameSave=bare, GameSave2=one)
        t.last(2)
        b, f = t.play(PAGE + "DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        t.same(b, f, "GameSave")
        t.check(same_story(f["GameSave2"], one) and f.get("GameSave2.bak") == one, "slot 2 was loaded at the start")

    def damaged(t):
        t.put(GameSave=one[:-9], GameSave_bak=one)
        b, f = t.play(PAGE + "DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        t.same(b, f, "GameSave.bak")
        t.check(old(f) == {"GameSave": one[:-9]} and len(f.get("GameSave", b"")) == SIZE, "the damaged file was put aside")

    def damagedload(t):
        t.put(GameSave=one, GameSave2=bare[:0x500] + b"xyz" + bare[0x503:])
        b, f = t.play(PAGE + "RIGHT DOWN ENTER . ENTER . . .")  # DOWN goes on to DELETE; its answer is NO
        t.check(b == f, "a damaged slot cannot be loaded")

    def cancelled(t):
        """NEW GAME, back from the name, save: nothing of the new one is in it"""
        t.put(GameSave=one)
        b, f = t.play("ENTER . . ENTER . . ENTER . . . ESC . . ESC . . ESC . . " + PAGE + "DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        t.check(f.get("GameSave.bak") == one and "GameSave2" not in f, "slot 1 is still in play")
        t.check(same_story(f["GameSave"], one) and all(x == y or x == 0 for x, y in zip(f["GameSave"][UNLOCKS], one[UNLOCKS])), "its adventure, cars and times are the same")

    def full(t):
        t.put(GameSave=one, **{f"GameSave{i}": bare for i in range(2, 9)})
        b, f = t.play("ENTER . . ENTER . . ENTER . . . ENTER . . " + "ESC . . ESC . . ESC . . " + PAGE + "DOWN DOWN DOWN ENTER")
        t.check(b == f, "no slot free: nothing is replaced")

    adventure = (rt.SCENARIOS["adventure"][1], 6200)

    def new(t):
        t.put(GameSave=one, GameSave3=bare)
        b, f = t.play("", "/autosave", raw=adventure)
        t.same(b, f, "GameSave", "GameSave3")
        two = f.get("GameSave2", bytes(SIZE))
        t.check(any(two[STORY:STORY + 4]) and not any(two[STORY + 0x1df4:STORY + 0x1dfc]), "the new adventure is in slot 2, without golden bricks")
        t.check(two[0x94c:0x7f6c] != one[0x94c:0x7f6c] or not any(one[0x94c:0x7f6c]), "it has not slot 1's garage")
        t.check(len(f) == 3, "nothing else was written")

    def newhere(t):
        """NEW GAME on the slots page, in slot 5"""
        t.put(GameSave=one)
        at = ["6:UP/D", "6.4:UP/D", "6.8:ENTER/D"] + [f"{8 + 0.4 * i:g}:RIGHT/D" for i in range(4)] + ["10:DOWN/D", "10.6:ENTER/D"]
        b, f = t.play("", "/autosave", raw=(",".join(at + adventure[0].split(",")[3:]), adventure[1]))
        t.same(b, f, "GameSave")
        t.check(len(f) == 2 and any(f["GameSave5"][STORY:STORY + 4]), "the new adventure is in slot 5")

    def left(t):
        """/noautosave: a new adventure left for the menu without being saved; then SAVE"""
        t.put(GameSave=one)
        keys = adventure[0].split(",200:")[0] + ",204:ESC/D,205:UP/D,205.6:ENTER/D,207:LEFT/D,207.6:ENTER/D"
        again, frames = script(PAGE + "DOWN DOWN ENTER . . LEFT ENTER . . . ENTER . .")
        moved = [f"{float(k.split(':')[0]) + 210:g}:{k.split(':')[1]}" for k in again.split(",")]
        b, f = t.play("", "/noautosave", raw=(keys + "," + ",".join(moved), frames + 210 * 30))
        t.check(f.get("GameSave.bak") == one and "GameSave2" not in f and same_story(f["GameSave"], one), "slot 1 is in play again, with its adventure")

    def pad(t):
        t.put(GameSave=one)
        keys, frames = script("UP UP A . . DOWN DOWN DOWN A . . DOWN A . LEFT A . . B")
        b, f = t.play("", raw=("", frames), env={"LR2_REPLAY_PAD": keys.replace("/D", "")})
        t.check(f.get("GameSave") == one and old(f) == {"GameSave2": one} and len(f) == 2, "copied and deleted with a gamepad")

    def mouse(t):
        """copy, delete answered with NO, delete answered with YES"""
        t.put(GameSave=one)
        clicks = [(7, .7, .65), (11, .3, .563), (15, .3, .64), (18, .575, .627), (21, .3, .64), (24, .452, .627)]
        b, f = t.play("", raw=("", 820), env={"LR2_REPLAY_PAD": ",".join(f"{s}:MOUSE/{x}/{y}" for s, x, y in clicks)})
        t.check(f.get("GameSave") == one and old(f) == {"GameSave2": one} and len(f) == 2, "copied and deleted with the mouse")

    def newbare(t):
        """a save without an adventure: a new one goes into it"""
        t.put(GameSave=bare)
        b, f = t.play("", "/autosave", raw=adventure)
        t.check(any(f["GameSave"][STORY:STORY + 4]) and f.get("GameSave.bak") == bare and len(f) == 2, "the adventure is in slot 1")

    def unsaved(t):
        """/noautosave: a new adventure that is left without being saved"""
        t.put(GameSave=one)
        b, f = t.play("", "/noautosave", raw=adventure)
        t.check(b == f, "nothing is written")

    def original(t):
        """/stretch: only GameSave, by the original's page"""
        t.put(GameSave=bare, GameSave2=one)
        t.last(2)
        b, f = t.play("UP UP ENTER . . DOWN ENTER . . LEFT ENTER . . . ENTER . .", "/stretch")
        t.same(b, f, "GameSave2")
        t.check(f.get("GameSave.bak") == bare and not any(f["GameSave"][STORY:STORY + 4]), "it saved to slot 1")

    tests = [look, copy, copyfails, delete, deleteno, deleteinplay, save, savefails, switch, nextstart, damaged, damagedload, cancelled, full,
             new, newhere, left, pad, mouse, newbare, unsaved, original]
    def one_test(test):
        t = Run(a, test.__name__)
        try:
            test(t)
        except (KeyError, subprocess.TimeoutExpired) as e:
            t.bad.append(f"{type(e).__name__} {e}")
        print(f"{test.__name__:13}" + ("pass" if not t.bad else "FAIL: NOT " + "; NOT ".join(t.bad)), flush=True)
        if not a.keep:
            shutil.rmtree(t.user, ignore_errors=True)
        return bool(t.bad)

    chosen = [t for t in tests if not a.only or t.__name__ in a.only]
    with ThreadPoolExecutor(a.jobs or (1 if a.exe.suffix == ".exe" and sys.platform != "win32" else 6)) as pool:
        failed = [bad for bad in pool.map(one_test, chosen) if bad]
    print("all pass" if not failed else f"{len(failed)} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
