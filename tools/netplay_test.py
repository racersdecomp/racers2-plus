#!/usr/bin/env python3
"""Two instances of our exe play one netplay race against each other on this computer (port/netplay.cpp).

  python tools/netplay_test.py [--ticks 1800] [--lag MS] [--jitter MS] [--loss PCT] [--delay N] [--map W T] [--laps N]
                               [--mode 0|1|2] [--vanish TICKS] [--races N] [--keys HOSTFILE JOINFILE]
                               [--unlike [WHAT]] [--speed N] [--seed N] [--show] [-- extra game switches]


Both go through the lobby; without --keys they are ready by themselves (/netauto). With --keys each plays its script of
menu keys (/netkeys, see port/netplay.cpp) instead, and its screenshots are written beside its log (the SDL GPU
backend, on the hidden desktop). A script ends with QUIT.

Both run headless (null Direct3D, silent sound, a desktop of their own) on the real clock, listen on 127.0.0.1 only,
have their own empty "My Documents", and drive by themselves (/netbot). The logs stay in build-port/runs/net-host and
net-join. Exit code 0 when both ran to the end without falling out of step."""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import port  # noqa: E402

PORT = 47624
BUILD = port.ROOT / "build-port"
TAPS = ("debugwrite", "p_sound", "p_userpath", "p_visible")


PROGRAM = {"x86": port.ROOT / "build-port/LEGORacers2.exe", "linux": port.ROOT / "build-linux/LEGORacers2"}
PREFIX = {"host": "", "join": "-2"}  # Linux: two Windows programs in one Wine prefix would end each other


class Run:
    """One side's running game: its process, its folder of logs, its user folder."""

    def __init__(self, proc, d, docs):
        self.proc, self.d, self.docs = proc, d, docs

    def log(self):
        file = self.d / "netplay.log"
        return file.read_text(errors="replace") if file.exists() else ""

    def outcome(self):
        """What became of the game (the launcher's word for Windows'), or None while it runs."""
        file = self.d / "result.txt"
        m = re.search(r"^outcome (\S+).*", file.read_text(errors="replace"), re.M) if file.exists() else None
        if m or self.proc.poll() is None:
            return m and m[1].lower()
        return "exit" if self.proc.returncode == 0 else f"exit-{self.proc.returncode}"

    def stop(self):
        self.proc.terminate()  # our own, by its handle; under the launcher the game is in its job
        self.proc.wait()


def start(role, a, rt, game_args):
    side = a.sides[role == "join"]
    windows = side == "x86"
    path = port.win if windows else str  # as the program sees it
    d = port.ROOT / "build-port" / "runs" / f"net-{a.name}{role}"
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    docs = port.REF / "d" / f"net{role}{os.getpid()}"
    (docs / "Games/LEGO Racers 2/Saved Games").mkdir(parents=True)
    env = dict(os.environ, LR2_USER_DIR=path(docs))
    if windows:
        syms = port.our_symbols()
        (d / "taps.txt").write_text("".join(f"{t} {syms[port.TAPS[t][1]]:08x}\n" for t in TAPS))
        env = dict({"LR2_GFX": "d3d8"}, **env)
        env.update(LR2HOOK_LOG=path(d / "tap.log"), LR2TAP_SYMS=path(d / "taps.txt"), LR2HOOK_DOCS=path(docs),
                   LR2HOOK_SOUNDLOG="NUL")
        if not a.show:
            env.update(LR2HOOK_HEADLESS="1", LR2HOOK_D3DDATA=path(rt.D3D_CAPTURE), LR2HOOK_HIDDEN_DESKTOP="1")
        env["PATH"] = str(port.BIN) + os.pathsep + env["PATH"]
        if port.LINUX and a.sides == ["x86", "x86"]:
            env["WINEPREFIX"] = env["WINEPREFIX"] + PREFIX[role]
    else:
        env.update(SDL_AUDIO_DRIVER="dummy", LP_NUM_THREADS="2")
        if not a.show and not a.keys:
            env["LR2_GFX_NOPRESENT"] = "1"  # nothing is drawn
    net = ["/host", str(a.port)] if role == "host" else ["/join", f"127.0.0.1:{a.port}"]
    net += ["/netbind", "127.0.0.1", "/netlog", path(d / "netplay.log"), "/netstates", path(d / "states.txt"), "/netend", str(a.ticks),
            "/netbot", path(port.ROOT / "tools/steer" / a.steer)]
    if a.speed > 1:
        net += ["/netspeed", str(a.speed)]
    if a.races:
        net += ["/netraces", str(a.races)]
    if a.cut:
        net += ["/netcut", str(a.cut)]
    if a.keys:
        net += ["/netkeys", path(Path(a.keys[role == "join"]).resolve())]
        env.update(LR2_GFX="sdl", LR2_FRAMEDUMP_DIR=path(d))
    else:
        net += ["/netauto"]
    for switch, value in (("/netlag", a.lag), ("/netjitter", a.jitter), ("/netloss", a.loss)):
        if value:
            net += [switch, str(value)]
    if role == "host":
        net += ["/netdelay", str(a.delay), "/netmap", str(a.map[0]), str(a.map[1]), "/netmode", str(a.mode)]
        if a.seed:
            net += ["/netseed", str(a.seed)]
        if a.laps:
            net += ["/netlaps", str(a.laps)]
    elif a.vanish:
        net += ["/netvanish", str(a.vanish)]
    size = ["/width", "640", "/height", "480"]
    if a.unlike and role == "join":
        net += ["/netunlike", str(a.unlike)]
        if a.unlike & 32:
            size = ["/width", "1000", "/height", "430"]
    timeout = a.timeout or 45 + a.ticks // (20 * max(a.speed, 1))
    exe, cwd = PROGRAM[side], Path(port.config()["game"]).parent
    cmd = [str(exe), "/windowed", *size, *net, *game_args]
    if windows:
        cmd = port.windows_command([path(BUILD / "lr2launch.exe"), "--timeout", str(timeout), "--result", path(d / "result.txt"),
                                    "--slots", "8", "--lockwait", "60", "--cwd", path(cwd), "--dll", path(BUILD / "lr2tap.dll"),
                                    path(exe), *cmd[1:]])
    p = subprocess.Popen(cmd, env=env, stdout=open(d / "launcher.txt", "w"), stderr=subprocess.STDOUT, cwd=None if windows else cwd)
    p.limit = time.time() + timeout + 30
    return Run(p, d, docs)


def compare_states(runs):
    """Every tick's hashes of the two sides. -> ticks compared, the first line that differs or None"""
    files = [[l.split() for l in (r.d / "states.txt").read_text().splitlines()] if (r.d / "states.txt").exists() else [] for r in runs]
    ours, theirs = ({tuple(l[:2]): l[2:] for l in f if len(l) == 6 and len(l[5]) == 8} for f in files)
    both = [k for k in ours if k in theirs]
    for k in both:
        if ours[k] != theirs[k]:
            return len(both), (k, ours[k], theirs[k])
    return len(both), None


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--ticks", type=int, default=1800)
    p.add_argument("--lag", type=int, default=0, help="one way, on each side")
    p.add_argument("--jitter", type=int, default=0)
    p.add_argument("--loss", type=int, default=0)
    p.add_argument("--delay", type=int, default=2)
    p.add_argument("--map", type=int, nargs=2, default=[0, 1])
    p.add_argument("--laps", type=int, default=0)
    p.add_argument("--mode", type=int, default=0, help="0 a race, 1 a league, 2 the tour")
    p.add_argument("--races", type=int, default=0, help="leave after this many races, not at the series' end")
    p.add_argument("--port", type=int, default=PORT)
    p.add_argument("--keys", nargs=2, metavar=("HOST", "JOIN"), help="menu key scripts")
    p.add_argument("--timeout", type=int, default=0, help="seconds")
    p.add_argument("--vanish", type=int, default=0, help="the joiner dies after this many ticks")
    p.add_argument("--unlike", type=int, nargs="?", const=63, default=0,
                   help="the joiner has other settings (/netunlike in port/netplay.cpp; 32: another window size); all without a number")
    p.add_argument("--seed", type=int, default=0, help="of the race; 0: another one each time")
    p.add_argument("--speed", type=int, default=1, help="times as fast; lag and jitter stay in real ms")
    p.add_argument("--sides", default="x86,x86", help="the host's build and the joiner's: x86 or linux (tools/linux.py)")
    p.add_argument("--steer", default="sandybay.txt", help="the waypoints both drive along, a file of tools/steer")
    p.add_argument("--cut", type=int, default=0, help="the race is over at that tick")
    p.add_argument("--name", default="", help="of the logs' folders, for several tests side by side (another --port each)")
    p.add_argument("--show", action="store_true", help="real windows on the desktop")
    a, extra = p.parse_known_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    a.sides = a.sides.split(",")
    a.name = a.name.lower()  # the game reads its command line in lower case, paths too
    runs = [start(role, a, rt, [x for x in extra if x != "--"]) for role in ("host", "join")]
    while any(run.proc.poll() is None for run in runs):
        if any(run.proc.poll() is not None for run in runs):  # once one is gone the other has 30 s to finish
            for run in runs:
                run.proc.limit = min(run.proc.limit, time.time() + 30)
        for run in runs:
            if run.proc.poll() is None and time.time() > run.proc.limit:
                run.stop()
        time.sleep(0.2)
    ok = True
    for role, run in zip(("host", "join"), runs):
        log = run.log()
        print(f"== {role} ({a.sides[role == 'join']}): {run.outcome() or 'no result'}")
        keep = [l for l in log.splitlines() if not re.search(r" race: tick |^object ", l)]
        print("\n".join(keep[-16:]))
        end = re.search(r" end: tick (\d+) .*hashes equal (\d+)", log)
        ended = bool(end) and (a.vanish > 0 or (int(end[2]) > 0 and "LOST THE" not in log and "HAS LEFT" not in log.split(" race over:")[0]
                                               and (int(end[1]) >= a.ticks or " race over:" in log)))
        ended = ended or (a.vanish > 0 and role == "join" and "vanishing" in log)
        ok = ok and ended and "DESYNC" not in log and "ERROR" not in log and run.outcome().startswith("exit") and "-" not in run.outcome()
        for _ in range(20):
            shutil.rmtree(run.docs, ignore_errors=True)
            if not run.docs.exists():
                break
            time.sleep(0.1)
    finishes = [re.findall(r"finish: tick (\d+) hash (.*)", run.log()) for run in runs]
    if finishes[0] and finishes[1]:
        same = finishes[0] == finishes[1]
        print(f"finish tick and hash {'equal' if same else 'DIFFER'}: {finishes}")
        ok = ok and same
    ticks, different = compare_states(runs)
    print(f"{ticks} ticks compared: " + (f"first difference in race and tick {different}" if different else "all equal"))
    ok = ok and ticks > 0 and not different
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
