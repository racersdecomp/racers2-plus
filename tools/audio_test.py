"""What a player hears, by level: the mixer's own output of scripted replays (LR2_REPLAY_AUDIO), not only the sound calls.

  python3 tools/audio_test.py [--exe build-linux/LEGORacers2] [--game DIR] [--save GameSave]

The exe: the Linux build by default; a Windows exe runs under Wine (WINEPREFIX and DISPLAY as PORTING.md "Linux"). The music
is turned down (plus.cfg), so what is left is the effects. Checked, in dB of the loudest tenth of a second:
- a menu move and a race's engines are as loud as they should be, on MEDIUM and, a little less, on HIGH sound quality;
- the volume kept in plus.cfg holds from the first sound on;
- more sounds play at once at a race's start than the original's 12, which "/stretch" keeps (PLUS.md "More sounds at once");
- the table of loaded sounds and that of samples keep a quarter free (LR2_SOUND_LOG);
- a loaded save with HIGH in it (made from --save, default the shared fixture; left out if there is none).
A few seconds in all. Exit 0: all right, 1: a level is wrong, 2: could not run."""
import argparse
import array
import math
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
import rt

MOVE = "6:DOWN/D,7:DOWN/D,8:DOWN/D"
TO_HIGH = rt.SCENARIOS["highsound"][1]  # chooses HIGH, back to the main menu by 27 s, moves at 28, 29, 30 s, race from 57 s
LOAD = "6:ENTER/D,9:ENTER/D,12:DOWN/D,14:ENTER/D,17:LEFT/D,19:ENTER/D"
RATE = 44100

# name: keys, seconds, sfxvolume, save's sound quality, [(what, from, to, dB at least, at most)]
# The levels are those of MEDIUM at the default volume; they equal the original's (PORTING.md "Pictures and sound"). HIGH is
# 6.5 dB under MEDIUM in the menu (Sound 3D.cpp c_plusCentre), less where cars are near.
MENU, ENGINE, HIGH = -21.5, -5.0, -28.5
RUNS = {
    "medium": (rt.SCENARIOS["race"][1], 46, None, None, [("race start", 33, 38, ENGINE - 4, ENGINE + 4)]),
    "menu": (MOVE, 10, None, None, [("menu move", 5.9, 9, MENU - 3, MENU + 3)]),
    "high": (TO_HIGH, 66, None, None, [("menu move", 27.9, 31, HIGH - 3, HIGH + 3), ("race start", 57, 64, ENGINE - 6, ENGINE + 2)]),
    # VolumeToDb: 40 (log10(10 v) - 1) dB: 0.3 is 17 dB under 0.8
    "kept volume": (MOVE, 10, 300, None, [("menu move", 5.9, 9, MENU - 20, MENU - 14)]),
    "/stretch": (rt.SCENARIOS["race"][1], 38, None, None, []),
    "save with MEDIUM": (LOAD, 40, None, 1, [("in the world", 25, 39, -24, -14)]),
    "save with HIGH": (LOAD, 40, None, 2, [("in the world", 25, 39, -28, -21)]),
}
# The most sounds that play at once: name: from, to (seconds), at least, at most. Six cars' engines alone are 12.
VOICES = {"medium": (33, 36, 15, 40), "high": (57, 60, 15, 40), "/stretch": (33, 36, 10, 12)}


def with_quality(save, quality):
    """The save with another sound quality (sGameData::m_SoundQuality) and its checksum (CalculateCheckSum)."""
    b = bytearray(save)
    struct.pack_into("<i", b, 0xA0, quality)
    struct.pack_into("<i", b, 0x7FB8, sum(b[i] * b[i + 1] for i in range(0x7FB7)))
    return bytes(b)


def run(a, name):
    keys, seconds, volume, quality, checks = RUNS[name]
    if quality is not None and not a.save.is_file():
        return True, [f"{name}: left out, no save {a.save}"]
    user = Path(tempfile.mkdtemp(prefix="lr2a"))
    try:
        folder = user / "Games" / "LEGO Racers 2"
        folder.mkdir(parents=True)
        (folder / "plus.cfg").write_text("musicvolume 0\n" + (f"sfxvolume {volume}\n" if volume is not None else ""))
        if quality is not None:
            (folder / "Saved Games").mkdir()
            (folder / "Saved Games" / "GameSave").write_bytes(with_quality(a.save.read_bytes(), quality))
        windows = a.exe.suffix == ".exe"
        path = port.win if windows else str
        raw = user / "audio.raw"
        env = dict(os.environ, LR2_REPLAY=path(user / "state.txt"), LR2_REPLAY_KEYS=keys, LR2_REPLAY_FRAMES=str(seconds * 30),
                   LR2_REPLAY_AUDIO=path(raw), LR2_REPLAY_VOICES=path(user / "voices.txt"),
                   LR2_SOUND_LOG=path(user / "sounds.log"), LR2_USER_DIR=path(user), LR2_GFX="sdl", LR2_GFX_NOPRESENT="1", LP_NUM_THREADS="2",
                   SDL_AUDIO_DRIVER="dummy")
        argv = port.windows_command([str(a.exe)]) if windows else [str(a.exe)]
        p = subprocess.run([*argv, "/windowed", "/noautosave", *([name] if name[0] == "/" else [])], cwd=a.game, env=env, capture_output=True, timeout=120)
        sound = array.array("f")
        if raw.exists():
            sound.frombytes(raw.read_bytes())
        if p.returncode or len(sound) < (seconds - 1) * RATE * 2:
            return False, [f"{name}: DID NOT FINISH (exit {p.returncode}, {len(sound) // 2 // RATE} s of sound)"]
        good, out = True, []
        for what, start, end, low, high in checks:
            step = RATE // 10 * 2
            level = max(math.sqrt(sum(x * x for x in sound[i:i + step]) / step)
                        for i in range(int(start * 10) * step, min(int(end * 10) * step, len(sound) - step), step))
            level = 20 * math.log10(level + 1e-9)
            ok = low <= level <= high
            good = good and ok
            out.append(f"{name}: {what} {level:.1f} dB ({low:g} to {high:g}): {'ok' if ok else 'WRONG'}")
        if name in VOICES:
            start, end, low, high = VOICES[name]
            most = max(map(int, (user / "voices.txt").read_text().split()[start * 30:end * 30]))
            good = good and low <= most <= high
            out.append(f"{name}: race start {most} sounds at once ({low} to {high}): {'ok' if low <= most <= high else 'WRONG'}")
        tables = [(bool(l[0]), *map(int, l[1:])) for l in re.findall(
            r"(refused )?sounds (\d+) of (\d+) samples (\d+) of (\d+)", (user / "sounds.log").read_text() if (user / "sounds.log").exists() else "")]
        ok = bool(tables) and all(not r and s <= n * 3 // 4 and p <= m * 3 // 4 for r, s, n, p, m in tables)
        good = good and ok
        out.append(f"{name}: loaded at once: " + ("sounds {1} of {2}, samples {3} of {4}".format(*max(tables, key=lambda t: t[1])) if tables else "no log")
                   + f": {'ok' if ok else 'WRONG'}")
        return good, out
    finally:
        shutil.rmtree(user, ignore_errors=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--exe", type=lambda s: Path(s).resolve(), default=ROOT / "build-linux" / "LEGORacers2")
    p.add_argument("--game", type=lambda s: Path(s).resolve(), help="folder of the game's files")
    p.add_argument("--save", type=Path)
    a = p.parse_args()
    a.game = a.game or Path(port.config()["game"]).parent
    a.save = a.save or Path(port.config()["shared"]) / "build-hook" / "rtsaves" / "continue1" / "GameSave"
    if not a.exe.is_file():
        port.die(f"no {a.exe}: build it first")
    with ThreadPoolExecutor(len(RUNS)) as pool:
        results = list(pool.map(lambda n: run(a, n), RUNS))
    for _, lines in results:
        print("\n".join(lines))
    return 0 if all(good for good, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
