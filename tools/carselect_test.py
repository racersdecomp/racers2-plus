"""PLUS: do the cars to choose from stay whole between two ticks? The CHOOSE CAR page and the car builder's row of cars are gone
through by script with several frames a tick (platform/Replay.h) and every frame presented is looked at:

  the car shown (CHOOSE CAR; the builder's view from above): nothing moves it, so a frame between two ticks has to be the picture of
      the one or of the other. A new car whose bricks come flying from the last one's is neither.
  the builder's row, which moves: what of it is not background has to lie between the ticks' number of pixels. Cars in pieces cover more.

  python tools/carselect_test.py [--rates 2,5] [--exe FILE] [--keep DIR]

Linux build (tools/linux.py build); needs a display (Xvfb will do) and Vulkan. About a minute. Exit 0 whole, 1 not, or a page not seen."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHOOSE = "6:ENTER/D,8:DOWN/D,10:ENTER/D,13:ENTER/D,16:ENTER/D,19:ENTER/D,22:ENTER/D,25:ENTER/D," + ",".join(
    f"{28 + 0.5 * k:g}:{'RIGHT' if k < 6 else 'LEFT'}/D" for k in range(8))
BUILDER = "6:ENTER/D,9:ENTER/D,13:ENTER/D,17:ENTER/D," + ",".join(f"{t}:ENTER/D" for t in range(50, 63, 2)) + (
    ",64:RIGHT/D,65.5:ENTER/D,68:RIGHT/D,69.2:RIGHT/D,70.4:RIGHT/D,71.6:LEFT/D")
# script, first step with more frames, steps, changes of car, parts of the 640 x 480 picture: (x0, y0, x1, y1, moves)
PAGES = {"choose car": (CHOOSE, 830, 965, 8, [(200, 150, 446, 380, False)]),
         "car builder": (BUILDER, 2030, 2175, 4, [(20, 170, 370, 380, False), (2, 66, 262, 116, True), (374, 66, 638, 116, True)])}
SAME = 60  # pixels: edges flicker by a few
MORE = 0.12  # of the pixels


def part(path, box):
    """The part of the picture, without what is close to its first pixel (the background): 0 there."""
    data = path.read_bytes()
    width, height = (int.from_bytes(data[k:k + 4], "little") for k in (18, 22))
    stride = width * 3 + 3 & ~3
    x0, y0, x1, y1, _ = box
    rows = []
    for y in range(y0, y1):
        at = 54 + (height - 1 - y) * stride
        rows.append(data[at + x0 * 3:at + x1 * 3])
    whole = b"".join(rows)
    ground = whole[:3]
    return [0 if abs(b - ground[0]) + abs(g - ground[1]) + abs(r - ground[2]) < 60 else b << 16 | g << 8 | r
            for b, g, r in zip(whole[::3], whole[1::3], whole[2::3])]


def far(p, q):
    return sum(1 for a, b in zip(p, q) if a != b and (abs((a >> 16) - (b >> 16)) + abs((a >> 8 & 255) - (b >> 8 & 255)) + abs((a & 255) - (b & 255)) > 60))


def run(job):
    a, name, rate = job
    keys, start, steps, changes, boxes = PAGES[name]
    user = Path(tempfile.mkdtemp(prefix="lr2cars"))
    shots = Path(a.keep).resolve() / f"{name.replace(' ', '')}{rate}" if a.keep else user / "shots"
    shots.mkdir(parents=True, exist_ok=True)
    try:
        last = start + (steps - start) * rate
        env = dict(os.environ, LR2_REPLAY=str(user / "state.txt"), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(steps),
                   LR2_REPLAY_PER_TICK=f"{rate},{start}", LR2_USER_DIR=str(user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1",
                   LR2_FRAMEDUMP=",".join(map(str, range(start, last + 1))), LR2_FRAMEDUMP_DIR=str(shots), SDL_AUDIO_DRIVER="dummy",
                   LP_NUM_THREADS="4")
        subprocess.run([str(a.exe.resolve()), "/windowed", "/noautosave", "/width", "640", "/height", "480", *a.args.split()], cwd=ROOT / "build-game",
                       env=env, capture_output=True, timeout=300)
        files = {int(p.stem[-6:]): p for p in shots.glob("frame-*.bmp")}
        good, out = len(files) >= (steps - start - 3) * rate, []
        for box in boxes:
            seen = {n: part(p, box) for n, p in files.items()}
            count = {n: sum(1 for v in p if v) for n, p in seen.items()}
            # which frames are a tick's own: any `rate` apart will do, the frames before and after are then of the two ticks
            swaps, bad, most = 0, [], 0.0
            for n, now in seen.items():
                b, c = n - rate, n + rate
                if b not in seen or c not in seen or now == seen[b] == seen[c]:
                    continue
                if box[4]:
                    off = max(min(count[b], count[c]) - count[n], count[n] - max(count[b], count[c])) / max(1, count[n])
                    limit = MORE
                    swaps += count[b] != count[c]
                else:
                    off = min(far(now, seen[b]), far(now, seen[c]))
                    limit = SAME
                    swaps += n - 1 in seen and far(now, seen[n - 1]) > 1000
                most = max(most, off)
                if off > limit:
                    bad.append(n)
            ok = not bad and swaps >= changes
            good = good and ok
            what = f"row, at most {most:.0%} beyond" if box[4] else f"car, at most {most:.0f} pixels of neither"
            out.append(f"{name}, {rate} frames a tick: {what}: " + ("whole" if ok else f"IN PIECES in {len(bad)} frames, first {min(bad)}" if bad
                                                                     else f"THE CARS DID NOT CHANGE ({swaps})"))
        if len(files) < (steps - start - 3) * rate:
            out.append(f"{name}: only {len(files)} frames")
        return good, "\n".join(out)
    finally:
        shutil.rmtree(user, ignore_errors=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--rates", type=lambda s: [int(x) for x in s.split(",")], default=[2, 5])
    p.add_argument("--exe", type=Path, default=ROOT / "build-linux/LEGORacers2")
    p.add_argument("--args", default="", help="switches for the game")
    p.add_argument("--keep", help="leave the pictures in this folder")
    a = p.parse_args()
    good = True
    with ProcessPoolExecutor(4) as pool:
        for ok, text in pool.map(run, [(a, name, rate) for name in PAGES for rate in a.rates]):
            good = good and ok
            print(text, flush=True)
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
