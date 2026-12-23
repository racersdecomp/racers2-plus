"""PLUS: the CHEATS pages (GAME OPTIONS and the pause menu), played by script (platform/Replay.h):

  the page by keyboard, pad and mouse; what is chosen is in plus.cfg and still there at the next start
  the button codes change the same settings
  the camera's cheats and the alien leave the racers and the race's random numbers as they are, to the bit; the mirrored steering and super speed do not
  /stretch (the original's ways) is not touched by any of it
  what is unlocked, and only after YES; an alien's adventure is saved as it was

  python tools/cheats_test.py [--exe FILE] [--only NAME,...] [--jobs N] [--keep DIR] [--save FILE]

--save: a GameSave with an adventure and all worlds open (default the harness's local fixture). Linux build (tools/linux.py build);
needs a display (Xvfb will do) and Vulkan. A few minutes. Exit 0 all good."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import port
import rt

ROOT = Path(__file__).resolve().parent.parent
NAMES = ("alien", "wideangle", "topdown", "mirror", "superspeed")  # the page's rows
CODES = {"alien": "R1 L1 R1 U1 D1 L1 R1 U2", "topdown": "L1 U3 R1 U3 L1 U3 R1 U3", "wideangle": "L3 R3 U3 D3 L3 R3", "mirror": "L4 R4 U4 D4",
         "superspeed": "L1 R1 U1 D1 R1 L1 U1 D1 L1 R1 U1 D1 R1 L1 U1 D1 L1 R1 U1 D1"}
PAGE = "DOWN DOWN DOWN ENTER . . DOWN DOWN DOWN ENTER . . "  # from the main menu
RACE = rt._TO_RACE + ",42:UP/D:20000,46:LEFT/D:900"
ADVENTURE = rt._ADV_CONTINUE + ",28:UP/D:3000,40:ESC/D,41:DOWN/D"


def script(text, at=6.0):
    keys = []
    for word in text.split():
        if word != ".":
            keys.append(f"{at:g}:{word}/D")
        at = round(at + 0.4, 1)
    return ",".join(keys), int((at + 1.5) * 30)


def code(name, at):
    key = {"L": "LEFT", "R": "RIGHT", "U": "UP", "D": "DOWN"}
    return rt._cheat_taps(at, [(key[g[0]], int(g[1:])) for g in CODES[name].split()])


class Run:
    def __init__(self, a, name):
        self.a, self.name, self.bad = a, name, []
        self.root = Path(a.keep).resolve() / name if a.keep else Path(tempfile.mkdtemp(prefix="lr2cheats"))
        shutil.rmtree(self.root, ignore_errors=True)
        self.user("")

    def user(self, name, save=False):
        """another player's folder"""
        self.home = self.root / (name or "one")
        self.cfg = self.home / "Games/LEGO Racers 2/plus.cfg"
        self.saves = self.cfg.parent / "Saved Games"
        self.saves.mkdir(parents=True, exist_ok=True)
        if save:
            shutil.copy(self.a.save, self.saves / "GameSave")

    def settings(self):
        rows = dict(l.split(None, 1) for l in self.cfg.read_text().splitlines()) if self.cfg.exists() else {}
        return {n: int(rows[n]) for n in NAMES if n in rows}

    def play(self, keys, frames, *switches, dump="", **env):
        """the rows of the state file without the sound's hash"""
        state = self.home / "state.txt"
        env = dict(os.environ, LR2_REPLAY=str(state), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(frames), LR2_USER_DIR=str(self.home),
                   LR2_GFX="sdl", LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", LR2_FRAMEDUMP=dump, LR2_FRAMEDUMP_DIR=str(self.home), **env)
        r = subprocess.run([str(self.a.exe.resolve()), "/windowed", "/width", "320", "/height", "240", *switches], cwd=ROOT / "build-game",
                           env=env, capture_output=True, timeout=900)
        rows = [l.split(" S ")[0] for l in state.read_text(errors="replace").splitlines()] if state.exists() else []
        self.check(r.returncode == 0 and len(rows) >= frames, f"the game ran to the end ({len(rows)} of {frames} frames, exit {r.returncode})")
        return rows

    def check(self, good, what):
        if not good:
            self.bad.append(what)
        return good

    def equal(self, got, want, what):
        self.check(got == want, f"{what}: {got}, not {want}")


ALL = {"alien": 1, "wideangle": 0, "topdown": 1, "mirror": 1, "superspeed": 1}


def keyboard(t):
    """all five the other way, then a new start and the first two back"""
    t.play(*script(PAGE + "ENTER . . ENTER DOWN RIGHT DOWN LEFT DOWN ENTER DOWN ENTER . ESC ESC ESC"))
    t.equal(t.settings(), ALL, "after the page")
    t.play(*script(PAGE + "ENTER . . ENTER DOWN ENTER . ESC"))
    t.equal(t.settings(), {**ALL, "alien": 0, "wideangle": 1}, "after the next start")


def pad(t):
    keys, frames = script(PAGE.replace("ENTER", "A") + "A . . A DOWN RIGHT DOWN LEFT DOWN A DOWN A . B B B")
    t.play("", frames, LR2_REPLAY_PAD=keys.replace("/D", ""))
    t.equal(t.settings(), ALL, "after the page")


def mouse(t):
    """names and values; EXIT; then the page again and two of them back"""
    at = lambda clicks: ",".join(f"{6 + 1.3 * i:g}:MOUSE/{x}/{y}" for i, (x, y) in enumerate(clicks))
    way = [(.66, .592), (.5, .592), (.5, .41)]
    row = lambda i: .36 + .065 * i
    clicks = way + [(.25, row(0)), (.66, row(1)), (.3, row(2)), (.66, row(3)), (.3, row(4)), (.22, row(5)), (.5, .41), (.66, row(0)), (.3, row(1))]
    t.play("", int((6 + 1.3 * len(clicks) + 1) * 30), LR2_REPLAY_PAD=at(clicks), dump=",".join(str(int((7 + 1.3 * i) * 30)) for i in range(len(clicks))))
    t.equal(t.settings(), {**ALL, "alien": 0, "wideangle": 1}, "after the clicks")


def codes(t):
    """in the main menu, each twice"""
    for name in NAMES:
        t.user(name)
        want = 0 if name == "wideangle" else 1
        t.play(code(name, 7), 450, *(["/fol"] if name == "mirror" else []))
        t.equal(t.settings(), {name: want}, "the code once")
        t.play(code(name, 7), 450, *(["/fol"] if name == "mirror" else []))
        t.equal(t.settings(), {name: 1 - want}, "the code again")


def race(t):
    rows = {}
    for name, cfg in (("none", None), ("alien", "alien 1"), ("wideangle", "wideangle 0"), ("topdown", "topdown 1"), ("mirror", "mirror 1"),
                      ("superspeed", "superspeed 1")):
        t.user(name)
        if cfg:
            t.cfg.write_text(cfg + "\n")
        # words 4 and 6 are the generators for what is not critical: effects by where the camera is
        rows[name] = [[w for i, w in enumerate(l.split()) if i not in (4, 6)] for l in t.play(RACE, 1650, dump="1550")]
    first = {n: next((i for i, (a, b) in enumerate(zip(rows["none"], rows[n])) if a != b), None) for n in rows}
    for name in ("alien", "wideangle", "topdown"):
        t.check(first[name] is None, f"{name} leaves the race as it is (differs from frame {first[name]})")
    for name in ("mirror", "superspeed"):
        t.check(first[name] is not None, f"{name} changes the race")
    pictures = {n: (t.root / n / "frame-001550.bmp").read_bytes() for n in rows}
    for name in ("alien", "wideangle", "topdown"):
        t.check(pictures[name] != pictures["none"], f"{name} is seen")


def stretch(t):
    """the same race and picture with every cheat set and with none, and no page"""
    got = []
    for name, cfg in (("none", None), ("all", "alien 1\nwideangle 1\ntopdown 1\nmirror 1\nsuperspeed 1\n")):
        t.user(name)
        if cfg:
            t.cfg.write_text(cfg)
        got.append((t.play(RACE, 1650, "/stretch", dump="1550"), (t.home / "frame-001550.bmp").read_bytes()))
    t.check(got[0][0] == got[1][0], "the race is the same")
    t.check(got[0][1] == got[1][1], "the picture is the same")
    t.user("page")
    t.play(*script(PAGE + "ENTER . . ENTER DOWN ENTER . ESC ESC"), "/stretch")
    t.equal(t.settings(), {}, "without the page")


def pause(t):
    """by the pause menu of a race"""
    t.play(rt._TO_RACE + ",42:UP/D:2500," + script("ESC . UP UP ENTER . . ENTER DOWN ENTER DOWN ENTER ESC ESC .", 45)[0], 1650)
    t.equal(t.settings(), {"alien": 1, "wideangle": 0, "topdown": 1}, "after the page")


def unlock(t):
    """without a save: the other worlds are open in ARCADE only after YES"""
    drive = "ESC . . ESC . . ESC . . UP UP UP . ENTER . . . DOWN ENTER . . . . . "
    modes = {}
    for name, answer in (("no", "LEFT RIGHT ENTER"), ("yes", "LEFT . ENTER")):
        t.user(name)
        keys, frames = script(PAGE + "DOWN ENTER . . DOWN LEFT ENTER . . " + answer + " . . " + drive)
        t.play(keys, frames, dump=f"{frames - 60},{frames - 5}")
        modes[name] = (t.home / f"frame-{frames - 5:06d}.bmp").read_bytes()
    t.check(modes["no"] != modes["yes"], "the list of worlds differs")


def adventure(t):
    """CAR UPGRADES only after YES, by the autosave; the same with an alien"""
    page = "UP UP ENTER . . DOWN ENTER . . DOWN DOWN DOWN ENTER . . {} . . ESC . ESC . . "
    leave = "DOWN ENTER . . LEFT ENTER"
    saves = {}
    for name, cfg, answer in (("no", None, "ENTER"), ("yes", None, "LEFT ENTER"), ("alien", "alien 1\n", "LEFT ENTER")):
        t.user(name, save=True)
        if cfg:
            t.cfg.write_text(cfg)
        keys = rt._ADV_CONTINUE + ",28:UP/D:2000," + script("ESC . " + page.format(answer) + leave, 40)[0]
        t.play(keys, 1950, "/autosave", dump="1330,1500,1700,1900")
        saves[name] = (t.saves / "GameSave").read_bytes()
    differ = lambda a, b: [i for i, (x, y) in enumerate(zip(a[:-4], b[:-4])) if x != y]
    t.check(saves["no"] == t.a.save.read_bytes(), "after NO nothing is written")
    t.check(differ(saves["no"], saves["yes"]), "after YES the upgrades are in the save")
    t.equal(differ(saves["yes"], saves["alien"]), [], "bytes an alien changes")


TESTS = (keyboard, pad, mouse, codes, race, stretch, pause, unlock, adventure)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--save", type=Path)
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--only", type=lambda s: s.split(","))
    p.add_argument("--jobs", type=int, default=6)
    p.add_argument("--keep", help="leave the tests' user folders in here (contains saves: never commit)")
    a = p.parse_args()
    a.save = a.save or Path(port.config()["shared"]) / "build-hook/rtsaves/continue1/GameSave"
    tests = [t for t in TESTS if not a.only or t.__name__ in a.only]

    def one(test):
        t = Run(a, test.__name__)
        try:
            test(t)
        except (OSError, subprocess.TimeoutExpired) as e:
            t.bad.append(repr(e))
        if not a.keep:
            shutil.rmtree(t.root, ignore_errors=True)
        return t

    bad = 0
    with ThreadPoolExecutor(a.jobs) as pool:
        for t in pool.map(one, tests):
            print(f"{t.name}: {'; '.join(t.bad) or 'good'}", flush=True)
            bad += bool(t.bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
