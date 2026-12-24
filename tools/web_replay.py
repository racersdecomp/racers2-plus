#!/usr/bin/env python3
"""The browser build against a native one (on Windows the 32-bit one, on Linux the Linux one): both run the same scripted, fixed-step replay (platform/Replay.h,
tools/port_replay.py); the game state (all random streams) and sound state of every frame are compared bit for bit, and
dumped frames pixel for pixel.

  python tools/web_replay.py SCENARIO [--frames N] [--shot N,N] [--port N] [--native linux|x86] [--plus]
                             [--site classic|plus [--native-of DIR]]

--site: not the development page but the public site (the goldenbrick.racing repository), as its `site.mjs local` runs it at --port:
its programs and its packed game files. Classic is compared with the Linux build of racers2-portable's checkout: --native-of DIR.

Scenarios and keys are tools/rt.py's; a save fixture is put into the page's file system, in a user directory of its own.
Both get the same switches (tools/port.py OUR_ARGS): "/stretch" sets how many sounds play at once, and the picture's shape
decides which effects are in view, which draw from the cosmetic random streams. --plus: without "/stretch", Plus as played.
Build first: tools/web.py build, and tools/port.py build (Windows) or tools/linux.py build (Linux). Needs Chrome or Edge
(--edge); on Linux the pinned Chrome (fetch_portable_toolchain.py --web), whose software Vulkan driver (SwiftShader) then
draws the native side too: two rasterisers differ in more edge pixels than the limit allows. Everything is written under
build-web/replay/. A browser shows one frame per screen refresh: 6000 frames take 100 s. Exit 0 equal, 1 different,
2 could not run or does not apply to a browser (NOT_IN_BROWSER)."""
import argparse
import base64
import json
import os
import struct
import subprocess
import sys
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port
import port_replay
import web

# The SCREEN RESOLUTION slider is there only with more than one display mode (Menu.cpp), and SDL's browser driver lists
# one: the page has no modes to choose from. The scripted keys would move through another menu than the native build's.
NO_MODES = "a browser has one display mode, so the menu has no SCREEN RESOLUTION slider"
NOT_IN_BROWSER = {"resolution": NO_MODES, "resolutionw": NO_MODES}


def pixels(path):
    """A 24-bit BMP -> (width, height, rows of bytes without the padding)"""
    data = path.read_bytes()
    width, height = struct.unpack("<ii", data[18:26])
    stride = (width * 3 + 3) & ~3
    return width, height, b"".join(data[54 + y * stride:54 + y * stride + width * 3] for y in range(height))


def compare_pictures(native, browser, frames):
    ok = True
    for n in frames:
        name = f"frame-{n:06d}.bmp"
        if not (native / name).exists() or not (browser / name).exists():
            print(f"  frame {n}: missing")
            ok = False
            continue
        (w, h, a), (bw, bh, b) = pixels(native / name), pixels(browser / name)
        if (w, h) != (bw, bh):
            print(f"  frame {n}: {w}x{h} native, {bw}x{bh} web")
            ok = False
            continue
        worst = [max(abs(a[i + k] - b[i + k]) for k in range(3)) for i in range(0, len(a), 3) if a[i:i + 3] != b[i:i + 3]]
        big = sum(d > 8 for d in worst)
        print(f"  frame {n}: {len(worst)} of {w * h} pixels differ, {big} by more than 8 of 255")
        ok = ok and big * 1000 <= w * h  # a rasteriser's edge pixels are allowed
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenario")
    ap.add_argument("--frames", type=int)
    ap.add_argument("--shot", default="", help="frames to dump, comma separated")
    ap.add_argument("--port", type=int, default=8421)
    ap.add_argument("--edge", action="store_true")
    ap.add_argument("--native", choices=["linux", "x86"], default="x86" if sys.platform == "win32" else "linux")
    ap.add_argument("--present", action="store_true", help="Linux: draw every frame, not only the dumped ones")
    ap.add_argument("--site", choices=["classic", "plus"])
    ap.add_argument("--native-of", type=Path, help="--site: the checkout whose Linux build is the native side")
    ap.add_argument("--plus", action="store_true", help='both sides without "/stretch": Plus as it is played')
    a = ap.parse_args()
    if a.plus:
        port.OUR_ARGS = [x for x in port.OUR_ARGS if x != "/stretch"]
    if a.native_of:
        port_replay.BUILDS["linux"] = a.native_of.resolve() / "build-linux"
    os.environ["LR2_SHARED"] = port.config()["shared"]
    import rt
    if a.scenario not in rt.SCENARIOS:
        port.die(f"unknown scenario {a.scenario}")
    extra = rt._SCENARIO_ENV.get(a.scenario, {})
    if a.scenario in NOT_IN_BROWSER:
        port.die(f"{a.scenario}: not applicable in a browser: {NOT_IN_BROWSER[a.scenario]}")
    keys = rt.SCENARIOS[a.scenario][1]
    frames = a.frames or rt.SCENARIOS[a.scenario][2] * 30
    shots = [int(n) for n in a.shot.split(",") if n]

    print(f"{a.scenario}: {frames} frames", flush=True)
    icd = web.TOOLS / "chrome/vk_swiftshader_icd.json"
    before = dict(os.environ)
    if a.native == "linux":
        os.environ.setdefault("VK_DRIVER_FILES", str(icd))
    rows, ok = port_replay.run(a.native, a.scenario, keys, frames, "", extra, a.shot or None)
    os.environ.clear()
    os.environ.update(before)
    native_shots = port_replay.shot_dir(a.native, a.scenario, "")

    out = web.BUILD / "replay" / a.scenario
    out.mkdir(parents=True, exist_ok=True)
    for old in out.iterdir():
        old.unlink()
    env = {"LR2_REPLAY": "/replay.txt", "LR2_REPLAY_KEYS": keys, "LR2_REPLAY_FRAMES": str(frames)}
    files = {}
    for ours, theirs in (("LR2_REPLAY_STEER", "LR2HOOK_AUTOSTEER"), ("LR2_REPLAY_ACTIONS", "LR2HOOK_ACTIONS")):
        if theirs in extra:
            env[ours] = f"/{ours}.txt"
            files[env[ours]] = Path(extra[theirs]).read_bytes()
    if "LR2_SAVES" in extra:  # port_replay.run above has checked that the fixture is there
        env["LR2_USER_DIR"] = "/user"
        for f in (Path(port.config()["shared"]) / "build-hook" / "rtsaves" / extra["LR2_SAVES"]).iterdir():
            files[f"/user/Games/LEGO Racers 2/Saved Games/{f.name}"] = f.read_bytes()
    files = {p: base64.b64encode(b).decode() for p, b in files.items()}
    if sys.platform != "win32" and not a.present:  # a software GPU draws a race too slowly: only the dumped frames
        env["LR2_GFX_NOPRESENT"] = "1"
    if shots:
        env.update(LR2_FRAMEDUMP=a.shot, LR2_FRAMEDUMP_DIR="/dump")
    # Before the page's own script: hang the files on the Module it will make.
    inject = out / "inject.js"
    inject.write_text("let M; Object.defineProperty(window, 'Module', { configurable: true, get: () => M, set: v => { M = v;\n"
                      "  v.preRun.push(() => { v.FS.mkdirTree('/dump');\n"
                      f"    for (const [p, b] of Object.entries({json.dumps(files)})) {{\n"
                      "      v.FS.mkdirTree(p.slice(0, p.lastIndexOf('/')) || '/');\n"
                      "      v.FS.writeFile(p, Uint8Array.from(atob(b), c => c.charCodeAt(0))); } }); } });\n")
    if "LR2_GFX_NOPRESENT" in env:  # headless Chrome ticks at 15 Hz while no canvas changes: the next frame at once
        with inject.open("a") as f:
            f.write("const lr2Tick = new MessageChannel(), lr2Waiting = [];\n"
                    "lr2Tick.port1.onmessage = () => lr2Waiting.shift()(performance.now());\n"
                    "window.requestAnimationFrame = f => { lr2Waiting.push(f); lr2Tick.port2.postMessage(0); };\n")
    query = ["env=" + urllib.parse.quote(f"{k}={v}", safe=":,/=") for k, v in env.items()]
    query.append("args=" + ",".join(port.OUR_ARGS))

    first = []
    if a.site:
        query.append("stay")
        first = ["wait:2", f"eval:[...document.querySelectorAll('button')].find(b => b.textContent.startsWith('Run {a.site.title()}')).click()"]
    server = None if a.site else subprocess.Popen([sys.executable, str(ROOT / "tools/web.py"), "serve", "--port", str(a.port)],
                                                  stdout=subprocess.DEVNULL)
    try:
        for _ in range(100):
            try:
                urllib.request.urlopen(f"http://127.0.0.1:{a.port}/", timeout=1).close()
                break
            except OSError:
                server and server.poll() is None or port.die("the server did not start")
        # each "until" gives up after 300 s
        steps = first + ["until:main returned|the game ended|^crashed|^Failed:|^Uncaught|THE TAB CRASHED"] * (1 + frames // 4000)
        steps += [f"get:/dump/frame-{n:06d}.bmp:{out / f'frame-{n:06d}.bmp'}" for n in shots]
        steps.append(f"get:/replay.txt:{out / 'replay.txt'}")
        p = subprocess.run([str(web.NODE), str(ROOT / "tools/web_browser.mjs"), *(["--edge"] if a.edge else []),
                            "--port", str(a.port), "--inject", str(inject), "--query", "&".join(query), *steps],
                           capture_output=True, text=True, errors="replace")
        (out / "console.log").write_text(p.stdout, errors="replace")
    finally:
        if server:
            server.kill()  # ours, by its handle

    full = next((l for l in p.stdout.splitlines() if "the game's heap has no" in l), None)
    if full:
        print(f"  {full.strip()}")
        ok = False
    state = out / "replay.txt"
    lines = state.read_text().splitlines() if state.exists() else []
    theirs = [l.split() for l in lines if l[:1].isdigit()]
    finished = bool(lines) and lines[-1].startswith("end ")
    print(f"  web: {len(theirs)} frames" + ("" if finished else f": DID NOT FINISH (see {out / 'console.log'})"))
    ok = port_replay.compare(rows, theirs, ["native", "web"]) and ok and finished
    # port_replay leaves the cosmetic random streams out (the original's may differ from run to run); ours must not.
    for i in sorted(port_replay.HEAD.index(n) for n in port_replay.COSMETIC):
        first = next((x[0] for x, y in zip(rows, theirs) if x[i:i + 1] != y[i:i + 1]), None)
        if first is not None:
            print(f"  {port_replay.HEAD[i]}: DIFFERENT from frame {first}")
            ok = False
    # port_replay leaves the sound's words to the pictures' own columns: here they count.
    sound = next((x[0] for x, y in zip(rows, theirs) if x[-1] != y[-1]), None)
    print(f"  sound state: {'equal' if sound is None else f'DIFFERENT from frame {sound}'}")
    ok = ok and sound is None
    if shots:
        ok = compare_pictures(native_shots, out, shots) and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
