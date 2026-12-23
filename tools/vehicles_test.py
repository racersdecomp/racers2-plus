#!/usr/bin/env python3
"""PLUS: every vehicle of the PLUS category, and how full the tables of fixed size get with them (src/Engine/Render/Limits.h).

  python3 tools/vehicles_test.py [--parts alone,split,swap,grid] [--only NAME,NAME...] [--fill 127,79] [--jobs 6]
      alone  each in a race of its own, the worlds and tracks in turn
      split  each walker and the red mech in a split screen, player 1
      swap   the adventure's CHANGE CAR in Sandy Bay's world, from one vehicle to the next, through the pause menu and the car builder
      grid   online races of eight: all of them in turn, then eight of each walker (tools/netplay_test.py)

New blocks of the game's heap are filled with a byte (LR2_HEAP_FILL), so that a value read before it is set is a huge number every
time and not what happened to lie there: 127 is 3.4e38 in every float, 79 is 3.5e9. Online races clear the heap themselves. All but
those are drawn at the farthest distance and the best quality, with shadow volumes. It fails on a crash, a race that is not reached, a
table more than three quarters full, or anything refused. Linux build (tools/linux.py build), the game's folder in build-game/, saves as for tools/port_replay.py."""
import argparse
import os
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
NAMES = """bricks berg blimp shuttle trex stegosaurus triceratops pteranodon plane 3wheeler redwalker fourlegs boulder bluemech marshopper
postvan towtruck policecar towncar coastcar coasttrike digger dumper sitedumper lifeboat dinghy firedinghy coastheli fireheli policeheli newsheli
transporter arcticheli cargoplane snowplane submarine redhover bluehover purplehover beigehover spacebuggy polarbear albatross icemonster firetruck
chill duster freeze ghost lightor snake warrior rocketracer sinister bonuscar""".split()  # in the order of /netcar 100, 101 ...
WALKERS = ["bricks", "redwalker", "fourlegs", "bluemech", "marshopper"]
SWAPS = [["fourlegs", "redwalker", "fourlegs"], ["trex", "fourlegs", "shuttle"], ["bluemech", "fourlegs", "bricks"], ["boulder", "berg", "fourlegs"]]
TRACKS = [w + t for t in ("", "_t1", "_t2") for w in ("race", "race_dino", "race_mars", "race_arctic", "race_xalax") if w + t not in ("race_t1", "race_t2")]


def order():
    """The game's own order: the row of the car builder."""
    text = (ROOT / "PLUS.md").read_text()
    numbers = {name: int(n) for name, n in re.findall(r"\| `(\w+)`[^|]*\| (\d+) ", text)}
    assert sorted(numbers.values()) == [100 + i for i in range(len(NAMES))] and all(numbers[n] == 100 + i for i, n in enumerate(NAMES)), "PLUS.md has other vehicles"


def swap_keys(names):
    """Adventure, CONTINUE; then for each: pause, CHANGE CAR, PLUS, along the row, FINISHED. -> keys, frames"""
    keys = ["6:ENTER/D", "9:ENTER/D", "12:DOWN/D", "14:ENTER/D", "17:LEFT/D", "19:ENTER/D"]
    t = 36.0
    for name in names:
        keys += [f"{t:g}:ESC/D", f"{t + 2:g}:DOWN/D", f"{t + 3:g}:DOWN/D", f"{t + 4:g}:ENTER/D"]
        t += 20
        keys += [f"{t:g}:RIGHT/D", f"{t + 2:g}:RIGHT/D", f"{t + 4:g}:ENTER/D"]
        t += 7
        for _ in range(NAMES.index(name)):
            keys.append(f"{t:g}:RIGHT/D")
            t += 1
        keys += [f"{t + 1:g}:ENTER/D", f"{t + 5:g}:ENTER/D"]
        t += 17
    return ",".join(keys), int(t * 30)


def play(title, keys, frames, switches, fill, races):
    """One replay -> title, what is wrong with it, how full the tables got"""
    user = Path(tempfile.mkdtemp(prefix="lr2veh"))
    try:
        shutil.copytree(Path(port.config()["shared"]) / "build-hook/rtsaves/continue1", user / "Games/LEGO Racers 2/Saved Games")
        (user / "Games/LEGO Racers 2/plus.cfg").write_text("drawdistance 3\ndetail 10\nquality 10\n")
        env = dict(os.environ, LR2_REPLAY=str(user / "state.txt"), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(frames), LR2_USER_DIR=str(user),
                   LR2_GFX="sdl", LR2_GFX_NOPRESENT="1", SDL_AUDIO_DRIVER="dummy", LP_NUM_THREADS="2", LR2_LIMITS_LOG=str(user / "limits.log"),
                   LR2_HEAP_FILL=str(fill))
        try:
            code = subprocess.run([str(EXE), "/windowed", "/noautosave", "/width", "640", "/height", "480", *switches], cwd=ROOT / "build-game", env=env,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
        lines = (user / "state.txt").read_text(errors="replace").splitlines() if (user / "state.txt").exists() else []
        modes = [r[1] for r in (l.split() for l in lines if l[:1].isdigit())]
        starts = sum(b in "34" and a not in "34" for a, b in zip(modes, modes[1:]))
        bad = [] if not code and lines and lines[-1].startswith("end") else [f"exit {code} after {len(modes)} of {frames} frames"]
        if starts != races:
            bad.append(f"{starts} worlds, not {races}")
        return title, bad, limits((user / "limits.log").read_text() if (user / "limits.log").exists() else "")
    finally:
        shutil.rmtree(user, ignore_errors=True)


def limits(text):
    most = {}
    for name, used, of in re.findall(r"^(\w+) (\d+) of (\d+)$", text, re.M):
        most[name] = max(most.get(name, (0, 0)), (int(used), int(of)))
    return most, sorted(set(re.findall(r"^(\w+) REFUSED$", text, re.M)))


def grid(title, cars, world, track, number):
    """An online race of eight -> as play()"""
    each = [x for i, c in enumerate(cars) for x in ("--each", str(i + 1), f"/netcar {100 + NAMES.index(c)}")]
    name = f"veh{number:02}"
    for old in (ROOT / "build-port/runs").glob(f"*{name}*/limits.log"):
        old.unlink()
    p = subprocess.run([sys.executable, str(ROOT / "tools/netplay_test.py"), "--players", "8", "--sides", "linux", "--ticks", "300", "--speed", "3", "--timeout", "100",
                        "--seed", "7", "--port", str(47700 + number * 10), "--map", str(world), str(track), "--name", name, *each],
                       capture_output=True, text=True, cwd=ROOT, env=dict(os.environ, LP_NUM_THREADS="1"))
    logs = [f.read_text() for f in (ROOT / "build-port/runs").glob(f"*{name}*/limits.log")]
    bad = [] if p.returncode == 0 else [f"netplay_test: exit {p.returncode}: {(p.stdout.strip().splitlines() or ['?'])[-1]}"]
    return title, bad + ([] if len(logs) == 8 else [f"{len(logs)} logs of tables, not 8"]), limits("\n".join(logs))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--parts", default="alone,split,swap,grid")
    p.add_argument("--only", default="")
    p.add_argument("--fill", default="127,79")
    p.add_argument("--jobs", type=int, default=6)
    a = p.parse_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    order()
    only, parts = a.only.split(",") if a.only else NAMES, a.parts.split(",")
    fills = [int(f) for f in a.fill.split(",")]
    jobs, rooms = [], []
    for i, name in enumerate(only):
        if "alone" in parts:
            track = TRACKS[i % len(TRACKS)]
            jobs.append((f"{name}, {track}", rt.SCENARIOS[track][1], 1400, ["/playas", name], fills[i % len(fills)], 1))
        if "split" in parts and name in WALKERS:
            jobs.append((f"{name}, split screen", rt.SCENARIOS["twoplayer"][1], 1900, ["/playas", name], fills[i % len(fills)], 1))
    if "swap" in parts:
        for i, names in enumerate(SWAPS):
            jobs.append((f"swaps {' '.join(names)}", *swap_keys(names), [], fills[i % len(fills)], 1 + len(names)))
    if "grid" in parts:
        cars = [[NAMES[(i + k) % len(NAMES)] for k in range(8)] for i in range(0, len(NAMES), 8)] if not a.only else []
        cars += [[w] * 8 for w in WALKERS if w in only]
        rooms = [(f"eight: {' '.join(c) if len(set(c)) > 1 else 'all ' + c[0]}", c, i % 5 if i < 7 else 0, 1 + i % 4 if i < 7 else 4, i) for i, c in enumerate(cars)]
    good, most, refused, total = True, {}, set(), 0
    with ThreadPoolExecutor(a.jobs) as alone, ThreadPoolExecutor(max(1, a.jobs // 3)) as online:
        for results in (alone.map(lambda j: play(*j), jobs), online.map(lambda r: grid(*r), rooms)):
            for title, bad, (full, left) in results:
                total += 1
                bad += [f"{t} refused" for t in left]
                bad += [f"{t} {u} of {of}" for t, (u, of) in full.items() if u * 4 > of * 3 and t != "grouped"]
                for t, v in full.items():
                    most[t] = max(most.get(t, (0, 0)), v)
                if bad or not full:
                    good = False
                    print(f"{title}: WRONG: {'; '.join(bad) or 'no log of the tables'}", flush=True)
    print(f"{total} runs. Most at once: " + ", ".join(f"{t} {u} of {of}" for t, (u, of) in most.items()))
    print("PASS" if good else "FAIL")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
