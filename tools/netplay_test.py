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
TAPS = ("debugwrite", "p_sound", "p_userpath", "p_visible")


def start(role, a, rt, game_args):
    d = port.BUILD / "runs" / f"net-{role}"
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    docs = port.REF / "d" / f"net{role}{os.getpid()}"
    (docs / "Games/LEGO Racers 2/Saved Games").mkdir(parents=True)
    syms = port.our_symbols()
    (d / "taps.txt").write_text("".join(f"{t} {syms[port.TAPS[t][1]]:08x}\n" for t in TAPS))
    env = dict({"LR2_GFX": "d3d8"}, **os.environ, LR2HOOK_LOG=str(d / "tap.log"), LR2TAP_SYMS=str(d / "taps.txt"), LR2HOOK_DOCS=str(docs),
               LR2HOOK_SOUNDLOG="NUL", LR2_USER_DIR=str(docs))
    if not a.show:
        env.update(LR2HOOK_HEADLESS="1", LR2HOOK_D3DDATA=str(rt.D3D_CAPTURE), LR2HOOK_HIDDEN_DESKTOP="1")
    env["PATH"] = str(port.BIN) + os.pathsep + env["PATH"]
    net = ["/host", str(a.port)] if role == "host" else ["/join", f"127.0.0.1:{a.port}"]
    net += ["/netbind", "127.0.0.1", "/netlog", str(d / "netplay.log"), "/netend", str(a.ticks),
            "/netbot", str(port.ROOT / "tools/steer/sandybay.txt")]
    if a.speed > 1:
        net += ["/netspeed", str(a.speed)]
    if a.races:
        net += ["/netraces", str(a.races)]
    if a.keys:
        net += ["/netkeys", str(Path(a.keys[role == "join"]).resolve())]
        env.update(LR2_GFX="sdl", LR2_FRAMEDUMP_DIR=str(d))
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
    cmd = [str(port.BUILD / "lr2launch.exe"), "--timeout", str(a.timeout or 150 + a.ticks // 20), "--result", str(d / "result.txt"),
           "--slots", "8", "--lockwait", "60", "--cwd", str(Path(port.config()["game"]).parent),
           "--dll", str(port.BUILD / "lr2tap.dll"), str(port.EXE), "/windowed", *size,
           *net, *game_args]
    p = subprocess.Popen(cmd, env=env, stdout=open(d / "launcher.txt", "w"), stderr=subprocess.STDOUT)
    return p, d, docs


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
    p.add_argument("--show", action="store_true", help="real windows on the desktop")
    a, extra = p.parse_known_args()
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    runs = [start(role, a, rt, [x for x in extra if x != "--"]) for role in ("host", "join")]
    ok = True
    for role, (proc, d, docs) in zip(("host", "join"), runs):
        proc.wait()
        result = (d / "result.txt").read_text(errors="replace") if (d / "result.txt").exists() else ""
        outcome = re.search(r"^outcome (\S+)", result, re.M)
        log = (d / "netplay.log").read_text(errors="replace") if (d / "netplay.log").exists() else ""
        print(f"== {role}: {outcome[1] if outcome else 'no result'}")
        lines = log.splitlines()
        keep = [l for l in lines if not re.search(r" race: tick |^object ", l)]
        print("\n".join(keep[-16:]))
        end = re.search(r" end: tick (\d+) .*hashes equal (\d+)", log)
        ended = bool(end) and (a.vanish > 0 or (int(end[2]) > 0 and "LOST THE" not in log and "HAS LEFT" not in log.split(" race over:")[0]
                                               and (int(end[1]) >= a.ticks or " race over:" in log)))
        ended = ended or (a.vanish > 0 and role == "join" and "vanishing" in log)
        ok = ok and ended and "DESYNC" not in log and "ERROR" not in log
        for _ in range(20):
            shutil.rmtree(docs, ignore_errors=True)
            if not docs.exists():
                break
            time.sleep(0.1)
    finishes = [re.findall(r"finish: tick (\d+) hash (.*)", (d / "netplay.log").read_text(errors="replace"))
                for _, d, _ in runs if (d / "netplay.log").exists()]
    if len(finishes) == 2 and finishes[0] and finishes[1]:
        same = finishes[0] == finishes[1]
        print(f"finish tick and hash {'equal' if same else 'DIFFER'}: {finishes}")
        ok = ok and same
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
