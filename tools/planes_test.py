#!/usr/bin/env python3
"""PLUS: the hidden planes (PLUS.md "Hidden planes"): a scripted flight in every free-roam world.

  python3 tools/planes_test.py [--worlds sandy,arctic,dino,mars,xalax] [--parts tour,edge,ceiling,dive,wild,back,pause,far,original,adventure] [--seeds 2] [--jobs 6]
      tour      takes off by driving up, flies a circle, comes down, stands still: back in the car
      edge      straight on for two minutes: turned back at the end of the world
      ceiling   climbs for a minute, then dives to the ground
      dive      dives at full speed, over and over: it may break, and is whole again each time
      wild      random keys for three minutes (--seeds runs)
      back      the talk button in the air: back in the car, and no new flight before the car has been away
      pause     paused in the air: everything stands still, then it goes on
      far       nobody near it: no flight, and the car drives as ever
      original  "/stretch", the original's mode: there is no plane
      adventure Sandy Bay in the adventure: CHANGE CAR in the air (the new car stands where it does without the flight), and the saves
                are the same byte for byte as without the flight

In all of them: the car stays where it stopped, the plane stays inside the world, never below the ground's lowest point, never in pieces
for longer than it takes, nothing is not a number, no fixed table is full. Linux build, the game's folder in build-game/."""
import argparse
import math
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port  # noqa: E402

EXE = ROOT / "build-linux/LEGORacers2"
# world: its place in the arcade menu, WorldID, beside the plane, reach, ceiling, lowest ground
WORLDS = {"sandy": (0, 0, (-378, 26, 315), 640, 330, 10), "dino": (1, 2, (38, 10.5, -449), 640, 300, 0), "mars": (2, 3, (-130, 50, -301), 480, 330, -30),
          "arctic": (3, 1, (-270, 80, 231), 640, 330, 25), "xalax": (4, 4, (210, 71, 111), 470, 330, 0)}
HIDDEN, RISE, AIR, GROUND, BURST, RETURN = range(6)
START = 38.0  # seconds: the car is put beside the plane
UP, DOWN, LEFT, RIGHT, FASTER, SLOWER, TALK = "UP", "DOWN", "LEFT", "RIGHT", "0x03", "SPACE", "0x04"


def key(at, name, hold=0.1):
    return f"{START + at:g}:{name}/D:{int(hold * 1000)}"


def menu(world):
    import rt
    n = WORLDS[world][0]
    keys = rt._cheat_taps(6, [("RIGHT", 1), ("UP", 2), ("RIGHT", 1), ("LEFT", 1), ("DOWN", 2), ("LEFT", 1)]).split(",")  # all tracks
    keys += ["9:ENTER/D", "10:DOWN/D", "11:ENTER/D"] + [f"{12.5 + .4 * i:g}:DOWN/D" for i in range(n)]
    return keys + [f"{14.5 + 2 * i:g}:ENTER/D" for i in range(9)]


def play(keys, seconds, switches, world, place, saves=None):
    """One replay -> rows of the plane's log, what is wrong with the run, the saves after it, the tables"""
    user = Path(tempfile.mkdtemp(prefix="lr2pln"))
    try:
        folder = user / "Games/LEGO Racers 2/Saved Games"
        if saves:
            shutil.copytree(saves, folder)
        actions = user / "actions.txt"
        actions.write_text(f"teleport {int(START * 1000)} {' '.join(str(int(v * 100)) for v in place)} {WORLDS[world][1]}\n")
        env = dict(os.environ, LR2_REPLAY=str(user / "state.txt"), LR2_REPLAY_KEYS=",".join(keys), LR2_REPLAY_FRAMES=str(int((START + seconds) * 30)),
                   LR2_REPLAY_ACTIONS=str(actions), LR2_REPLAY_PLANE=str(user / "plane.txt"), LR2_USER_DIR=str(user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1",
                   SDL_AUDIO_DRIVER="dummy", LP_NUM_THREADS="2", LR2_LIMITS_LOG=str(user / "limits.log"), LR2_HEAP_FILL="127")
        try:
            code = subprocess.run([str(EXE), "/windowed", "/width", "320", "/height", "240", *switches], cwd=ROOT / "build-game", env=env,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=400).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
        text = (user / "state.txt").read_text(errors="replace") if (user / "state.txt").exists() else ""
        bad = [] if not code and (text.splitlines() or [""])[-1].startswith("end") else [f"exit {code}"]
        log = (user / "plane.txt").read_text().splitlines() if (user / "plane.txt").exists() else []
        rows = [[float(v) for v in line.split()] for line in log if line.count(" ") == 13]
        limits = (user / "limits.log").read_text() if (user / "limits.log").exists() else ""
        bad += sorted({f"{t} refused" for t in re.findall(r"^(\w+) REFUSED$", limits, re.M)})
        bad += sorted({f"{t} {u} of {o}" for t, u, o in re.findall(r"^(\w+) (\d+) of (\d+)$", limits, re.M) if int(u) * 4 > int(o) * 3 and t != "grouped"})
        files = {str(f.relative_to(folder)): f.read_bytes() for f in sorted(folder.rglob("*")) if f.is_file()} if folder.exists() else {}
        return rows, bad, files
    finally:
        shutil.rmtree(user, ignore_errors=True)


def always(rows, world):
    """What has to be so whatever is flown."""
    reach, ceiling, low = WORLDS[world][3:]
    bad, burst, last, car = [], 0, None, None
    for r in rows:
        t, state, mode, x, y, z, speed = r[0], r[1], r[2], r[3], r[4], r[5], r[9]
        if any(math.isnan(v) or abs(v) > 1e6 for v in r):
            return bad + [f"not a number at {t / 1000:.1f} s"]
        if mode in (RISE, AIR, GROUND, BURST):
            if math.hypot(x, z) > reach + 110:
                bad.append(f"{math.hypot(x, z):.0f} m out at {t / 1000:.1f} s")
            if y > ceiling + 25 or y < low:
                bad.append(f"{y:.0f} m high at {t / 1000:.1f} s")
            car = car or r[11:14]
            if math.dist(car, r[11:14]) > 3.5:  # it may still settle
                bad.append(f"the car moved at {t / 1000:.1f} s")
            if last and mode != BURST and last[2] != BURST and math.dist(last[3:6], r[3:6]) > 4.5:
                bad.append(f"the plane jumped at {t / 1000:.1f} s")
        else:
            car = None
        burst = burst + 1 if mode == BURST and state == 1 else 0
        if burst > 90:
            bad.append(f"in pieces too long at {t / 1000:.1f} s")
        last = r
    return bad[:3]


def modes(rows):
    out = []
    for r in rows:
        if not out or out[-1] != r[2]:
            out.append(int(r[2]))
    return out


def flight(world, part, seed):
    """-> what is wrong, a line about it"""
    switches, place, seconds, keys = ["/noautosave", "/foyer" if world == "sandy" else "/explore"], WORLDS[world][2], 60, []
    if part == "tour":
        keys, seconds = [key(8, RIGHT, 5), key(16, LEFT, 3), key(20, DOWN, 28), key(24, SLOWER, 24)], 70
    elif part == "edge":
        seconds = 120
    elif part == "ceiling":
        keys, seconds = [key(4, UP, 60), key(66, DOWN, 34), key(70, SLOWER, 30)], 115
    elif part == "dive":
        keys = [k for i in range(8) for k in (key(5 + 14 * i, UP, 4), key(9.2 + 14 * i, DOWN, 9.5), key(9.2 + 14 * i, FASTER, 9.5), key(10 + 14 * i, RIGHT, i))]
        seconds = 120
    elif part == "wild":
        rnd = random.Random(f"{world} {seed}")
        for name in (UP, DOWN, LEFT, RIGHT, FASTER, SLOWER):
            t = 3 + rnd.random() * 6
            while t < 175 and len([k for k in keys if name in k]) < 15:
                hold = rnd.random() * rnd.choice((1, 4, 10))
                keys.append(key(round(t, 2), name, hold))
                t += hold + 0.3 + rnd.random() * 12
        seconds = 180
    elif part == "back":
        keys, seconds = [key(12, TALK), key(16, TALK)], 25
    elif part == "pause":
        keys, seconds = [key(10, "ESC"), key(16, "ESC")], 25
    elif part == "far":
        place, keys, seconds = tuple(v + (25 if i == 1 else 0) for i, v in enumerate(place)), [], 0
        keys = [f"{START - 8:g}:UP/D:6000"]
    elif part == "original":
        switches.append("/stretch")
        seconds = 10
    rows, bad, _ = play(menu(world) + keys, seconds, switches, world, place)
    seen = modes(rows)
    bad += always(rows, world)
    if not rows:
        return bad + ["the world was not reached"], ""
    end = rows[-1]
    if part == "original":
        return bad + ([] if seen == [-1] else [f"modes {seen}"]), "no plane"
    if part == "far":
        moved = math.dist(rows[0][11:14], end[11:14])
        return bad + ([] if seen == [HIDDEN] else [f"modes {seen}"]) + ([] if moved > 5 else ["the car did not drive"]), f"drove {moved:.0f} m"
    air = [r for r in rows if r[2] == AIR]
    if len(air) < 60:
        return bad + [f"it did not fly: modes {seen}"], ""
    high, far = max(r[4] for r in air), max(math.hypot(r[3], r[5]) for r in air)
    note = f"{len(air) / 30:.0f} s in the air, up to {high:.0f} m, {far:.0f} m out, broken {seen.count(BURST)} times"
    if part in ("tour", "back"):
        if end[2] != HIDDEN or RETURN not in seen:
            bad.append(f"not back in the car: modes {seen}")
        elif part == "tour" and GROUND not in seen[seen.index(AIR):]:
            bad.append("it did not land")
        elif math.dist(next(r for r in rows if r[2] == AIR)[11:14], end[11:14]) > 3:
            bad.append("the car is elsewhere")
        elif seen.count(RETURN) != 1:
            bad.append(f"it took off again by itself: modes {seen}")
    if part == "edge" and (far < WORLDS[world][3] - 60 and seen.count(BURST) > 3):
        bad.append("it never got to the edge")
    if part == "ceiling":
        if high < WORLDS[world][4] - 40:
            bad.append(f"only {high:.0f} m high")
        if GROUND not in seen[seen.index(AIR):] and BURST not in seen:
            bad.append("it never came down")
    if part == "pause":
        still = [r for r in rows if (START + 12.5) * 1000 < r[0] < (START + 15.5) * 1000]
        if not still or any(math.dist(still[0][3:6], r[3:6]) > 0.01 for r in still):
            bad.append("it does not stand still in the pause")
        if math.dist(still[-1][3:6] if still else end[3:6], end[3:6]) < 30:
            bad.append("it did not go on")
    return bad, note


def adventure():
    """CONTINUE in Sandy Bay; the plane; CHANGE CAR in the air and back with a car: the saves against the same without the flight."""
    saves = Path(port.config()["shared"]) / "build-hook/rtsaves/continue1"
    keys = ["6:ENTER/D", "9:ENTER/D", "12:DOWN/D", "14:ENTER/D", "17:LEFT/D", "19:ENTER/D", key(12, "ESC"), key(14, DOWN), key(15, DOWN), key(16, "ENTER"),
            key(32, RIGHT), key(34, RIGHT), key(36, "ENTER"), key(40, "ENTER"), key(44, "ENTER")]
    x, y, z = WORLDS["sandy"][2]
    with ThreadPoolExecutor(2) as pool:
        (rows, bad, after), (other, bad2, without) = pool.map(lambda place: play(keys, 65, [], "sandy", place, saves), [(x, y, z), (x + 14, y, z)])
    bad += bad2 + always(rows, "sandy")
    if modes(rows) != [HIDDEN, GROUND, AIR, HIDDEN] or modes(other) != [HIDDEN]:
        return bad + [f"modes {modes(rows)} and {modes(other)}"], ""
    if math.dist(rows[-1][11:14], other[-1][11:14]) > 1:
        bad.append("the new car stands elsewhere than without the flight")
    if not after or after != without:
        bad.append("the saves differ")
    return bad, "CHANGE CAR in the air, the saves the same"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--worlds", default="sandy,arctic,dino,mars,xalax")
    p.add_argument("--parts", default="tour,edge,ceiling,dive,wild,back,pause,far,original,adventure")
    p.add_argument("--seeds", type=int, default=2)
    p.add_argument("--jobs", type=int, default=6)
    a = p.parse_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    parts, good = a.parts.split(","), True
    jobs = [(w, part, s) for w in a.worlds.split(",") for part in parts if part != "adventure" for s in range(a.seeds if part == "wild" else 1)]
    if "adventure" in parts:
        jobs.append(("sandy", "adventure", 0))
    with ThreadPoolExecutor(a.jobs) as pool:
        for (world, part, seed), (bad, note) in zip(jobs, pool.map(lambda j: adventure() if j[1] == "adventure" else flight(*j), jobs)):
            good &= not bad
            print(f"{world} {part}{seed if part == 'wild' else ''}: " + (f"WRONG: {'; '.join(bad)} ({note})" if bad else note), flush=True)
    print("PASS" if good else "FAIL")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
