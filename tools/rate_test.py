"""PLUS: does the simulation depend on the frame rate? One build, the same replay (platform/Replay.h) with one and with K frames
drawn per tick; the state at every tick has to be equal, bit for bit. Races only: menus and loading go on by the frame, so
the extra frames start ten steps after the racers are there.

  python tools/rate_test.py [--rates 3,5] [--args "/netsim"] [--exe FILE] [SCENARIO ...]
      --rates   frames per tick to compare with one: 3 is 90 a second, 5 is 150
      --stretch the original's mode: no pictures between ticks but the original's own (default: Plus as it is played)

Default: races in every world, a split screen and one with weapons. Linux build (tools/linux.py build). Autosteer is not used:
the driver reads the state between two input samples, so its keys can come a tick later. Exit 0 equal, 1 not."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import port
import port_replay

ROOT = Path(__file__).resolve().parent.parent
DEFAULT = ["race", "race_dino", "race_mars", "race_arctic", "race_xalax", "weapons", "twoplayer"]


def run(a, rt, name, rate, start):
    user = Path(tempfile.mkdtemp(prefix="lr2rate"))
    try:
        frames = port_replay.FRAMES.get(name) or rt.SCENARIOS[name][2] * 30
        env = dict(os.environ, LR2_REPLAY=str(user / "state.txt"), LR2_REPLAY_KEYS=rt.SCENARIOS[name][1], LR2_REPLAY_FRAMES=str(frames),
                   LR2_REPLAY_PER_TICK=f"{rate},{start}", LR2_USER_DIR=str(user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1",
                   SDL_AUDIO_DRIVER="dummy")
        extra = rt._SCENARIO_ENV.get(name, {})
        if "LR2HOOK_ACTIONS" in extra:
            env["LR2_REPLAY_ACTIONS"] = extra["LR2HOOK_ACTIONS"]
        if "LR2_SAVES" in extra:
            shutil.copytree(Path(port.config()["shared"]) / "build-hook/rtsaves" / extra["LR2_SAVES"], user / "Games/LEGO Racers 2/Saved Games")
        args = ["/windowed", "/noautosave", *(["/stretch"] if a.stretch else []), *a.args.split()]
        subprocess.run([str(a.exe), *args], cwd=ROOT / "build-game", env=env, capture_output=True, timeout=600)
        lines = (user / "state.txt").read_text(errors="replace").splitlines()
        return [l.split() for l in lines if l[:1].isdigit()], bool(lines) and lines[-1].startswith("end")
    finally:
        shutil.rmtree(user, ignore_errors=True)


def compare(a, rt, name):
    base, done = run(a, rt, name, 1, 0)
    start = next((int(r[0]) for r in base if len(r) > 8 and r[7] != "0"), None)
    if not done or start is None:
        return False, f"{name}: no race, or it did not finish"
    out, good = [], True
    for rate in a.rates:
        rows, done = run(a, rt, name, rate, start + 10)
        bad = [(r[0], [port_replay.column(i, r) for i in range(max(len(r), len(s))) if r[i:i + 1] != s[i:i + 1]
                       and port_replay.column(i, r) not in (*port_replay.COSMETIC, "sound")]) for r, s in zip(base, rows) if r != s]
        bad = [(f, c) for f, c in bad if c]
        equal = done and not bad and len(rows) == len(base)
        good = good and equal
        out.append(f"{name}: {rate} frames a tick from step {start + 10}: {'equal' if equal else 'DIFFERENT'} ({len(rows)} steps"
                   + (f"; {len(bad)} differ, first {bad[0][0]}: {', '.join(bad[0][1][:4])}" if bad else "") + ")")
    return good, "\n".join(out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--rates", type=lambda s: [int(x) for x in s.split(",")], default=[3])
    p.add_argument("--args", default="")
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--stretch", action="store_true")
    p.add_argument("names", nargs="*", metavar="SCENARIO")
    a = p.parse_args()
    os.environ["LR2_SHARED"] = str(port.config()["shared"])
    import rt
    good = True
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 4) // 3)) as pool:
        for ok, text in pool.map(lambda n: compare(a, rt, n), a.names or DEFAULT):
            good = good and ok
            print(text, flush=True)
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
