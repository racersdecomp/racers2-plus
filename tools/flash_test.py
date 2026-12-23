"""PLUS: does a picture between two ticks show something neither tick has? The menus are gone through by script with K frames a tick
(platform/Replay.h) and every frame presented is looked at: the mean colours of at least half of its 8 x 6 parts have to lie between
those of the frames one tick before and one tick after. A one-frame flash (a background drawn with another picture's opacity) does not.

  python tools/flash_test.py [--rates 2,3,5] [--exe FILE] [--keep DIR]

Linux build (tools/linux.py build); needs a display (Xvfb will do) and Vulkan. About half a minute. Exit 0 none, 1 flashes or no menu."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# 1 player and arcade, multiplayer and split screen, builder, options, load / save: in and out of each, some faster than the fades
KEYS = ("8:DOWN/D,8.6:ENTER/D,9:ENTER/D,9.5:ESC/D,9.9:ESC/D,10.4:DOWN/D,10.7:ENTER/D,11.2:ESC/D,11.8:UP/D,12.1:UP/D,12.4:ENTER/D,"
        "12.9:ENTER/D,13.4:ESC/D,13.8:ESC/D,14.3:DOWN/D,14.6:DOWN/D,14.9:DOWN/D,15.2:ENTER/D,15.6:ESC/D,16:DOWN/D,16.3:ENTER/D,16.8:ESC/D")
STEPS, START = 540, 60  # the extra frames start when the menu is there
WIDTH, HEIGHT = 320, 240
ACROSS, DOWN = 8, 6
TOLERANCE = 30  # of 255; what moves in the menus stays below 20


def parts(path):
    data = path.read_bytes()
    width, height = (int.from_bytes(data[k:k + 4], "little") for k in (18, 22))
    stride = width * 3 + 3 & ~3
    wide, high = width // ACROSS, height // DOWN
    out = []
    for part in range(ACROSS * DOWN):
        x, y = part % ACROSS * wide, (DOWN - 1 - part // ACROSS) * high
        rows = b"".join(data[54 + k * stride + x * 3:54 + k * stride + (x + wide) * 3] for k in range(y, y + high, 2))
        out += [sum(rows[c::3]) / (len(rows) // 3) for c in (2, 1, 0)]
    return out


def run(a, rate):
    user = Path(tempfile.mkdtemp(prefix="lr2flash"))
    shots = Path(a.keep).resolve() / f"rate{rate}" if a.keep else user / "shots"
    shots.mkdir(parents=True, exist_ok=True)
    try:
        frames = START + (STEPS - START) * rate
        env = dict(os.environ, LR2_REPLAY=str(user / "state.txt"), LR2_REPLAY_KEYS=KEYS, LR2_REPLAY_FRAMES=str(STEPS),
                   LR2_REPLAY_PER_TICK=f"{rate},{START}", LR2_USER_DIR=str(user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1",
                   LR2_FRAMEDUMP=",".join(map(str, range(START, frames + 1))), LR2_FRAMEDUMP_DIR=str(shots), SDL_AUDIO_DRIVER="dummy",
                   LP_NUM_THREADS="4")
        subprocess.run([str(a.exe.resolve()), "/windowed", "/noautosave", "/width", str(WIDTH), "/height", str(HEIGHT)], cwd=ROOT / "build-game",
                       env=env, capture_output=True, timeout=300)
        seen = {int(p.stem[-6:]): parts(p) for p in sorted(shots.glob("frame-*.bmp"))}
    finally:
        shutil.rmtree(user, ignore_errors=True)
    bad, most = [], 0.0
    for n, now in seen.items():
        before, after = seen.get(n - rate), seen.get(n + rate)
        if not before or not after:
            continue
        off = [max(max(min(b, c) - v, v - max(b, c)) for v, b, c in zip(now[k:k + 3], before[k:k + 3], after[k:k + 3]))
               for k in range(0, len(now), 3)]
        off = sorted(off)[len(off) // 2]  # half of the picture: the ring and the pages' boxes swing back and forth, the background not
        most = max(most, off)
        if off > TOLERANCE:
            bad.append((n, off))
    changes = sum(1 for n in seen if n + rate in seen and sum(abs(x - y) for x, y in zip(seen[n][-3:], seen[n + rate][-3:])) > 20)
    good = len(seen) >= (STEPS - START - 5) * rate and changes > 20 and not bad  # the backgrounds did change
    print(f"{rate} frames a tick: {len(seen)} frames, {changes} in a change of background, at most {most:.0f} beyond both ticks: "
          + ("no flash" if good else "FLASHES at " + ", ".join(f"{n} ({off:.0f})" for n, off in bad[:12]) if bad else "THE MENUS WERE NOT SEEN"),
          flush=True)
    return good


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--rates", type=lambda s: [int(x) for x in s.split(",")], default=[2, 3, 5])
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--keep", help="leave the pictures in this folder")
    a = p.parse_args()
    with ThreadPoolExecutor(3) as pool:
        return 0 if all(list(pool.map(lambda r: run(a, r), a.rates))) else 1


if __name__ == "__main__":
    sys.exit(main())
