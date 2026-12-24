#!/usr/bin/env python3
"""Two to eight instances of our exe play one netplay race against each other on this computer (port/netplay.cpp).

  python tools/netplay_test.py [--players N] [--sides SIDE,SIDE...] [--ticks 1800] [--lag MS] [--jitter MS] [--loss PCT]
                               [--delay N] [--map W T] [--laps N] [--mode 0|1|2] [--races N] [--cut TICKS]
                               [--each K "SWITCHES"]... [--gone K,K...] [--keys FILE FILE...] [--unlike [WHAT]] [--speed N] [--hitch MS]
                               [--seed N] [--show] [-- extra game switches]

The first side opens the room (/host), the others join it (/join). --sides names the build of each, x86, x64, linux or web; fewer
names than players are used in turn. All go through the lobby; without --keys they are ready by themselves (/netauto).
With --keys each plays its script of menu keys (/netkeys, see port/netplay.cpp) instead, and its screenshots are written
beside its log (the SDL GPU backend, on the hidden desktop). A script ends with QUIT.

--code plays by room code instead of by address: the room service runs on this computer (tools/rooms.py), the first side opens
a room and the others join it once its code is known. "/netblock N" on a side keeps it from a direct connection with number N of
the room service (1 is the first side), so that somebody must pass their datagrams on. In a joiner's --keys script @CODE is
the code; with --menu no side is told anything on its command line: the scripts begin in the main menu.

--each gives one side switches of its own, such as --each 3 "/netvanish 600" (it dies without a word), "/netbye 600" (it
leaves properly) or "/netdesync 600"; name that side in --gone too: it is not expected to finish.

All run headless (null Direct3D, silent sound, a desktop of their own) on the real clock, listen on 127.0.0.1 only,
have their own empty "My Documents", and drive by themselves (/netbot). The logs stay in build-port/runs/net-host,
net-join, net-join2 ... Under Wine every Windows side needs a prefix of its own: $WINEPREFIX, $WINEPREFIX-2, ...
Exit code 0 when all ran to the end without falling out of step."""
import argparse
import atexit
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


PROGRAM = {"x86": port.ROOT / "build-port/LEGORacers2.exe", "linux": port.ROOT / "build-linux/LEGORacers2",
           "x64": port.ROOT / "build-port-x64/LEGORacers2.exe"}


class Run:
    """One side's running game: its process, its folder of logs, its user folder."""

    def __init__(self, proc, d, docs, side):
        self.proc, self.d, self.docs, self.side = proc, d, docs, side

    def log(self):
        file = self.d / ("launcher.txt" if self.side == "web" else "netplay.log")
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


def role_name(index):
    return "host" if index == 0 else "join" if index == 1 else f"join{index}"


def browser_steps(script, d):
    """A --keys script as steps of tools/web_browser.mjs: the browser's own key presses, clicks and pictures."""
    names = {"UP": "ArrowUp", "DOWN": "ArrowDown", "LEFT": "ArrowLeft", "RIGHT": "ArrowRight", "ENTER": "Enter", "ESC": "Escape", "SPACE": "Space"}
    steps, now = ["until: lobby$"], 0.0
    for line in script.splitlines():
        at, what, *more = line.split()
        if what == "QUIT":
            break
        steps.append(f"wait:{max(0.0, float(at) - now):.2f}")
        now = float(at)
        steps.append(f"shot:{d / more[0]}.png" if what == "SHOT" else f"click:{more[0].replace('/', ':')}" if what == "CLICK" else f"key:{names.get(what, what.lower())}:0.12")
    return steps


def start_web(a, d, net, script=""):
    """The browser build in headless Chrome (tools/web_browser.mjs); its log comes over the page's console."""
    import base64
    import json
    import urllib.parse

    import rooms
    import web
    steer = base64.b64encode((port.ROOT / "tools/steer" / a.steer).read_bytes()).decode()
    inject = d / "inject.js"
    inject.write_text("let M; Object.defineProperty(window, 'Module', { configurable: true, get: () => M, set: v => { M = v;\n"
                      f"  v.preRun.push(() => v.FS.writeFile('/steer.txt', atob({json.dumps(steer)}))); }} }});\n"
                      # headless Chrome ticks at 15 Hz while no canvas changes: the next frame a little later
                      "window.requestAnimationFrame = f => setTimeout(() => f(performance.now()), 4);\n")
    number = rooms.free_port()
    server = subprocess.Popen([sys.executable, str(port.ROOT / "tools/web.py"), "serve", "--port", str(number)],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    atexit.register(server.kill)
    query = "nomovies&" + ("" if script else "env=LR2_GFX_NOPRESENT=1&") + "args=" + urllib.parse.quote(",".join(net), safe=",/:")
    steps = browser_steps(script, d) if script else ["wait:1", "until:main returned|^Failed:|^Uncaught|THE TAB CRASHED",
                                                     f"get:/states.txt:{d / 'states.txt'}"]
    return subprocess.Popen([str(web.NODE), str(port.ROOT / "tools/web_browser.mjs"), "--port", str(number), "--inject", str(inject),
                             "--query", query, *steps], stdout=open(d / "launcher.txt", "w"), stderr=subprocess.STDOUT)


def start(index, a, rt, game_args):
    role = role_name(index)
    side = a.sides[index]
    windows = side == "x86"
    path = port.win if windows or side == "x64" else str  # as the program sees it
    if side == "web":
        path = lambda file: {"netplay.log": "/dev/stdout", a.steer: "/steer.txt"}.get(Path(file).name, "/" + Path(file).name)
    d = port.ROOT / "build-port" / "runs" / f"net-{a.name}{role}"
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    docs = port.REF / "d" / f"net{role}{os.getpid()}"
    saved = docs / "Games/LEGO Racers 2/Saved Games"
    saved.mkdir(parents=True)
    for k, file in getattr(a, "save", ()):
        if int(k) == index + 1:
            shutil.copyfile(file, saved / "GameSave")
    own = [f"elo {a.rating[index]}"] if index in getattr(a, "rating", {}) else []
    own += [f"name {a.names[index]}"] if any(getattr(a, "names", [])[index:index + 1]) else []
    if own:
        (docs / "Games/LEGO Racers 2/plus.cfg").write_text("\n".join(own) + "\n", encoding="latin-1")
    if any(getattr(a, "profiles", [])[index:index + 1]):
        shutil.copyfile(a.profiles[index], docs / "Games/LEGO Racers 2/profile.cfg")
    env = dict(os.environ, LR2_USER_DIR=path(docs), LR2_SOUND_LOG=path(d / "sounds.log"), LR2_LIMITS_LOG=path(d / "limits.log"))
    if windows:
        syms = port.our_symbols()
        (d / "taps.txt").write_text("".join(f"{t} {syms[port.TAPS[t][1]]:08x}\n" for t in TAPS))
        env = dict({"LR2_GFX": "d3d8"}, **env)
        env.update(LR2HOOK_LOG=path(d / "tap.log"), LR2TAP_SYMS=path(d / "taps.txt"), LR2HOOK_DOCS=path(docs),
                   LR2HOOK_SOUNDLOG="NUL")
        if not a.show:
            env.update(LR2HOOK_HEADLESS="1", LR2HOOK_D3DDATA=path(rt.D3D_CAPTURE), LR2HOOK_HIDDEN_DESKTOP="1")
        env["PATH"] = str(port.BIN) + os.pathsep + env["PATH"]
        nth = a.sides[:index].count("x86")
        if port.LINUX and nth:  # two Windows programs in one Wine prefix would end each other
            env["WINEPREFIX"] += f"-{nth + 1}"
    else:
        env.update(SDL_AUDIO_DRIVER="dummy", LP_NUM_THREADS="2")
        if not a.show and not a.keys:
            env["LR2_GFX_NOPRESENT"] = "1"  # nothing is drawn
    if a.menu:
        net = ["/skipintro", "/roomserver", a.rooms]
    elif a.code:
        net = ["/roomserver", a.rooms, "/netroom", "host" if role == "host" else a.code]
    else:
        net = ["/host", str(a.port)] if role == "host" else ["/join", f"127.0.0.1:{a.port}"]
    if "web" not in a.sides:  # a browser does not offer 127.0.0.1
        net += ["/netbind", "127.0.0.1"]
    net += ["/netlog", path(d / "netplay.log"), "/netstates", path(d / "states.txt"), "/netend", str(a.ticks),
            "/netbot", path(port.ROOT / "tools/steer" / a.steer)]
    if a.speed > 1:
        net += ["/netspeed", str(a.speed)]
    if a.hitch:
        net += ["/nethitch", str(a.hitch)]
    if a.races:
        net += ["/netraces", str(a.races)]
    if a.cut:
        net += ["/netcut", str(a.cut)]
    if a.keys:
        script = d / "keys.txt"
        script.write_text(Path(a.keys[index]).read_text().replace("@CODE", str(a.code)))
        if side != "web":
            net += ["/netkeys", path(script)]
        env.update(LR2_GFX="sdl", LR2_FRAMEDUMP_DIR=path(d))
    else:
        net += ["/netauto", "/netplayers", str(len(a.sides) - bool(a.late))]
    for switch, value in (("/netlag", a.lag), ("/netjitter", a.jitter), ("/netloss", a.loss)):
        if value:
            net += [switch, str(value)]
    if role == "host":
        net += ["/netdelay", str(a.delay), "/netmap", str(a.map[0]), str(a.map[1]), "/netmode", str(a.mode)]
        if a.seed:
            net += ["/netseed", str(a.seed)]
        if a.laps:
            net += ["/netlaps", str(a.laps)]
    window = getattr(a, "window", (640, 480))
    size = ["/width", str(window[0]), "/height", str(window[1])]
    if a.unlike and index:
        net += ["/netunlike", str(a.unlike)]
        if a.unlike & 32:
            size = ["/width", "1000", "/height", "430"]
    for which, switches in a.each:
        if int(which) == index + 1:
            net += switches.split()
    if side == "web":
        p = start_web(a, d, [*size, *net, *game_args], script.read_text() if a.keys else "")
        p.limit = time.time() + (a.timeout or 90 + a.ticks // (20 * max(a.speed, 1)))
        return Run(p, d, docs, side)
    timeout = a.timeout or 60 + a.ticks // (20 * max(a.speed, 1))
    exe, cwd = PROGRAM[side], Path(port.config()["game"]).parent
    cmd = [str(exe), "/windowed", *size, *net, *game_args]
    if side == "x64":  # no harness there; a 64-bit prefix of its own (two Windows programs in one would end each other)
        cmd = port.windows_command(cmd)
        env["WINEPREFIX"] = os.environ.get("LR2_WINEPREFIX64") or env.get("WINEPREFIX", "")
    if windows:
        cmd = port.windows_command([path(BUILD / "lr2launch.exe"), "--timeout", str(timeout), "--result", path(d / "result.txt"),
                                    "--slots", "24", "--lockwait", "60", "--cwd", path(cwd), "--dll", path(BUILD / "lr2tap.dll"),
                                    path(exe), *cmd[1:]])
    p = subprocess.Popen(cmd, env=env, stdout=open(d / "launcher.txt", "w"), stderr=subprocess.STDOUT, cwd=None if windows else cwd)
    p.limit = time.time() + timeout + 30
    return Run(p, d, docs, side)


def check_ratings(runs, gone, start):
    """The ratings that every side computed after each race, and what each has in its plus.cfg (not on the web). -> all right"""
    good, seen = True, {}
    for i, r in enumerate(runs):
        log = r.log()
        if i not in gone:
            races = re.findall(r"((?: *\d+ rating: racer .*\n)+)", log)
            for k, race in enumerate(reversed(races)):  # who came later has only the last ones
                lines = re.findall(r"rating: (racer .*)", race)
                if seen.setdefault(k, lines) != lines:
                    good = False
                    print(f"RATINGS DIFFER on {r.d.name}: {lines}, not {seen[k]}")
        kept = re.findall(r"rating kept: (\d+), at the start (\d+)", log)
        file = r.docs / "Games/LEGO Racers 2/plus.cfg"
        m = re.search(r"^elo (\d+)", file.read_text("latin-1"), re.M) if file.exists() else None
        if kept or m:
            has = m[1] if m else str(start.get(i, 1000))
            wrong = r.side != "web" and kept and has != kept[-1][0]
            good = good and not wrong
            print(f"rating of side {i + 1}: {' '.join(f'{b}->{a}' for a, b in kept)}, stored {has if r.side != 'web' else '?'}{' WRONG' if wrong else ''}")
    for k in sorted(seen, reverse=True):
        print("\n".join(seen[k]))
    return good


def check_sounds(runs):
    """How full the tables of loaded sounds and samples (LR2_SOUND_LOG; a browser does not tell) and of objects got. -> all right
    A full table is right only if LR2_SOUND_SLOTS made it small to try that out; else a quarter must stay free."""
    good, small = True, "LR2_SOUND_SLOTS" in os.environ
    text = "".join((r.d / "sounds.log").read_text() for r in runs if (r.d / "sounds.log").exists())
    lines = re.findall(r"(refused )?sounds (\d+) of (\d+) samples (\d+) of (\d+)", text)
    if not lines:
        return all(r.side == "web" for r in runs)
    refused = sum(bool(l[0]) for l in lines)
    for what, most, of in (("sounds", *max((int(l[1]), int(l[2])) for l in lines)), ("samples", *max((int(l[3]), int(l[4])) for l in lines))):
        ok = most <= of * 3 // 4 or (small and what == "sounds")
        good = good and ok
        print(f"{what} loaded at once: {most} of {of}: {'ok' if ok else 'TOO NEAR THE END'}")
    objects = [(int(n), int(of)) for r in runs for n, of in re.findall(r" loaded: .* (\d+) of (\d+) objects", r.log())]
    if objects:
        most, of = max(objects)
        good = good and most <= of * 3 // 4
        print(f"objects after loading: {most} of {of}: {'ok' if most <= of * 3 // 4 else 'TOO NEAR THE END'}")
    if small or refused:
        print(f"sounds refused: {refused}: {'ok' if bool(refused) == small else 'WRONG'}")
    return good and bool(refused) == small


def compare_states(runs, gone=()):
    """Every tick's hashes of all sides. -> ticks at least two have, ticks all have, the first line that differs or None.
    gone: those who left; their last ticks are theirs alone, as their last controls may not have reached the others"""
    seen, count, different = {}, {}, None
    for r in runs:
        file = r.d / "states.txt"
        lines = file.read_text().splitlines() if file.exists() else []
        for line in lines[:-12] if r in gone else lines:
            f = line.split()
            if len(f) == 6 and len(f[5]) == 8:
                key = (f[0], int(f[1]))  # the race's own number: who comes later has not seen all
                count[key] = count.get(key, 0) + 1
                if seen.setdefault(key, f[2:]) != f[2:] and (different is None or key < different[0]):
                    different = (key, seen[key], f[2:], r.d.name)
    return sum(c > 1 for c in count.values()), sum(c == len(runs) for c in count.values()), different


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
    p.add_argument("--keys", nargs="+", help="menu key scripts, one a side")
    p.add_argument("--timeout", type=int, default=0, help="seconds")
    p.add_argument("--players", type=int, default=0, help="default: as many as --sides names")
    p.add_argument("--each", nargs=2, action="append", default=[], metavar=("K", "SWITCHES"), help="switches for side K, from 1")
    p.add_argument("--gone", default="", help="sides that do not finish, from 1: 3,4")
    p.add_argument("--unlike", type=int, nargs="?", const=127, default=0,
                   help="the joiners have other settings (/netunlike in port/netplay.cpp; 32: another window size, 64: every cheat of the CHEATS page the other way); all without a number")
    p.add_argument("--seed", type=int, default=0, help="of the race; 0: another one each time")
    p.add_argument("--speed", type=int, default=1, help="times as fast; lag and jitter stay in real ms")
    p.add_argument("--hitch", type=int, default=0, help="ms that every frame of a race takes longer: from 34 on it runs several ticks")
    p.add_argument("--sides", default="x86,x86", help="the builds: x86, x64 (LR2_WINEPREFIX64: its Wine prefix), linux (tools/linux.py), or web with --code (tools/web.py)")
    p.add_argument("--steer", default="sandybay.txt", help="the waypoints all drive along, a file of tools/steer")
    p.add_argument("--late", type=int, default=0, help="the last side starts this many seconds later: it watches the first race and drives in the next; use --races 2")
    p.add_argument("--cut", type=int, default=0, help="the race is over at that tick")
    p.add_argument("--name", default="", help="of the logs' folders, for several tests side by side (another --port each)")
    p.add_argument("--code", action="store_true", help="by room code, with a room service on this computer")
    p.add_argument("--outage", type=float, nargs=2, default=[], metavar=("FROM", "TO"),
                   help="with --code: the room service is down between these seconds after all sides have started")
    p.add_argument("--save", nargs=2, action="append", default=[], metavar=("K", "FILE"), help="a saved game for side K, from 1 (not on the web)")
    p.add_argument("--menu", action="store_true", help="with --code and --keys: from the main menu")
    p.add_argument("--show", action="store_true", help="real windows on the desktop")
    p.add_argument("--rating", default="", help="the players' ratings at the start, by side: 1000,1200 (not on the web)")
    p.add_argument("--window", type=int, nargs=2, default=[640, 480], metavar=("WIDTH", "HEIGHT"))
    p.add_argument("--names", default="", help="the players' own names, by side: FOX,OWL (not on the web)")
    p.add_argument("--profiles", default="", help="the players' profiles, by side: FILE,FILE (not on the web)")
    a, extra = p.parse_known_args()
    a.profiles = a.profiles.split(",")
    a.names = a.names.split(",")
    a.rating = {i: int(x) for i, x in enumerate(a.rating.split(",")) if x}
    if not (0 <= a.map[0] <= 4 and 1 <= a.map[1] <= 4):
        p.error("--map: a world from 0 to 4 and a track from 1 to 4")
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    a.sides = a.sides.split(",")
    count = a.players or len(a.sides)
    a.sides = [a.sides[i % len(a.sides)] for i in range(count)]
    gone = [int(x) - 1 for x in a.gone.split(",") if x]
    a.name = a.name.lower()  # the game reads its command line in lower case, paths too
    extra = [x for x in extra if x != "--"]
    service = None
    if a.code:
        import rooms
        number = rooms.free_port()
        a.rooms, service = f"ws://127.0.0.1:{number}", rooms.start(number)
        atexit.register(service.kill)
    runs = [start(0, a, rt, extra)]
    if a.code:
        for _ in range(600):
            m = re.search(r" room ([A-Z0-9]{6}), number 1$", runs[0].log(), re.M)
            if m or runs[0].proc.poll() is not None:
                break
            time.sleep(0.1)
        if not m:
            runs[0].stop()
            sys.exit(f"the first side has no room\n{runs[0].log()}")
        a.code = m[1]
    runs += [start(i, a, rt, extra) for i in range(1, count - bool(a.late))]
    if a.late:
        time.sleep(a.late)
        runs.append(start(count - 1, a, rt, extra))
    outage = [time.time() + x for x in a.outage]
    while any(run.proc.poll() is None for run in runs):
        if outage and time.time() > outage[0]:
            outage.pop(0)
            if len(outage) == 1:
                service.kill()
                service.wait()
            else:
                service = rooms.start(number, store=service.store)
                atexit.register(service.kill)
        if any(run.proc.poll() is not None for i, run in enumerate(runs) if i not in gone):
            for run in runs:  # once one is through the others have 30 s to finish
                run.proc.limit = min(run.proc.limit, time.time() + 30)
        for run in runs:
            if run.proc.poll() is None and time.time() > run.proc.limit:
                run.stop()
        time.sleep(0.2)
    ok = check_ratings(runs, gone, a.rating)
    for i, run in enumerate(runs):
        log = run.log()
        print(f"== {role_name(i)} ({run.side}): {run.outcome() or 'no result'}")
        keep = [l for l in log.splitlines() if not re.search(r" race(?: cost)?: |^object | grid ", l)]
        print("\n".join(keep[-16 if count < 4 else -9:]))
        end = re.search(r" end: tick (\d+) .*hashes equal (\d+)", log)
        fine = "ERROR" not in log and "crash" not in (run.outcome() or "crash")
        if i not in gone:
            fine = (fine and bool(end) and int(end[2]) > 0 and "alone: " not in log.split(" race over:")[0].split(" end: ")[0]
                    and (int(end[1]) >= a.ticks or " race over:" in log) and run.outcome() == "exit"
                    and (bool(gone) or "DESYNC" not in log))
        hung = [int(ms) for ms in re.findall(r" stood still for (\d+) ms", log)]
        if max(hung, default=0) > 3000:  # less may be the loading of the menus
            print(f"a frame took {max(hung)} ms")
            fine = False
        if not fine:
            print("^^ not as it should be")
        ok = ok and fine
        for _ in range(20):
            shutil.rmtree(run.docs, ignore_errors=True)
            if not run.docs.exists():
                break
            time.sleep(0.1)
    finishes = [re.findall(r"finish: tick (\d+) hash (.*)", run.log()) for i, run in enumerate(runs) if i not in gone]
    if any(finishes):
        most = max(finishes, key=len)  # who came later has only the last ones
        same = all(f and f == most[-len(f):] for f in finishes) if a.late else all(f == most for f in finishes)
        print(f"finish tick and hash {'equal' if same else 'DIFFER'}: {most if same else finishes}")
        ok = ok and same
    ticks, everybody, different = compare_states([run for i, run in enumerate(runs) if not (i in gone and "DESYNC" in run.log())],
                                                 [runs[i] for i in gone])
    print(f"{ticks} ticks compared ({everybody} on all sides): " + (f"first difference in race and tick {different}" if different else "all equal"))
    ok = ok and ticks > 0 and not different
    ok = check_sounds(runs) and ok
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
