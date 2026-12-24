"""Runtime check: run our decompiled functions inside the original game (lr2hook harness).

Usage (via tools/rt.sh, from any worktree; everything is non-interactive and time-bounded):
  rt.sh build                          hook_build.sh + static self-check
  rt.sh run [--all] [--allow X ...] [--deny X ...] [--known-bad] [--timeout N] [--shot] [--nodll]
                                       one launch; X = unit.cpp | 0xaddr | all.
                                       Default list: `default deny` (zero hooks); --all = `default allow`.
  rt.sh bisect [--from all|known-good|u1.cpp,u2.cpp] [--max N] [--timeout N] [--reset]
                                       find the minimal set of units (then functions) that makes boot fail.
                                       Results are cached, so rerunning continues where it stopped.
  rt.sh unit <unit.cpp> [--timeout N] [--isolated]
                                       PASS / FAIL / NOT-HIT for one unit on top of the known-good set
                                       (all units minus hook/lr2hook_known_bad.txt); --isolated: that unit alone.
  rt.sh status                         known-bad list and the last results.
  rt.sh scenario boot|menu|race|list [--zero]
                                       canned runs (args, scripted keys, timeout) with coverage numbers.
  rt.sh addr 0xADDR ...                owner of a game or DLL address (function, unit, offset).
  rt.sh coverage [--top N] [--fns K] [--unit u.cpp,...] [--only s1,s2]
                                       (tools16) union coverage over the stored scenario hit sets
                                       ($LR2_SHARED/build-hook/rtcov/) and the never-hit functions by unit.
  rt.sh coverage --nonexact            (cov1) restrict to functions below 100% in build/reccmp.json (run cmp.sh first):
                                       the equivalent-not-identical tail that only runtime evidence backs.
  rt.sh scenario race_<dino|mars|arctic|xalax>[_t1|_t2]   (cov1) arcade races in the other worlds / tracks (save fixture)
  rt.sh scenario fullfire|weapons|options2                 (cov1) weapon-button taps (no weapon fired yet), more options
  rt.sh scenario NAME --deny 0xADDR    (tools16) also leave these functions unhooked (look past a known crash);
                                       LR2_RT_DENY=0xADDR,... does the same for any command (bisect too).
  rt.sh bisect --scenario NAME         (tools16) bisect a scenario's crash / unreached probe (its keys, env, probe).

Exit codes: 0 pass, 1 fail (crash, early exit, culprit found), 2 harness error (build, lock, setup).
Details of every launch go to build-hook/rt/ (the paths are printed): result, mapped crash, log, list.
Pass = the game is still running at the timeout and no unhandled exception was recorded.
"""

import argparse
import concurrent.futures
import bisect as bs
import csv
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import zlib

import lr2paths
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHARED = Path(os.environ.get("LR2_SHARED") or ROOT)
BDIR = ROOT / os.environ.get("LR2_HOOK_BUILD", "build-hook")
RTDIR = BDIR / "rt"
GAME = os.environ.get("LR2_GAME_EXE", r"C:\Program Files (x86)\LEGO Media\LEGO Racers 2\LEGO Racers 2.exe")
KNOWN_BAD = ROOT / "hook" / "lr2hook_known_bad.txt"
CACHE_DIR = RTDIR / "cache"
RUNS = RTDIR / "runs"
# Machine-wide pool of concurrent game launches (named mutexes in lr2launch, released by the kernel if
# a launcher dies). Measured ceiling:. Override with $RT_SLOTS.
# CPU threads one game launch reserves from the machine-wide budget (tools/slots.py, class "game"). (perfA) measured
# with the launcher's process accounting (result.txt cpu_ms / elapsed_ms).
GAME_CPU = int(os.environ.get("RT_GAME_CPU", "1"))


class _cpu_hold:
    """slots.hold(GAME_CPU, "game") that records how long the acquisition waited (self.wait, seconds)."""

    def __enter__(self):
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import slots
        import time
        t0 = time.time()
        # perfB2: a land's runtime smoke launches in class verify (LR2_RT_CLASS), so the verify hold on class game
        # (slots.held_for_verify) does not make the merge pipeline's own launch wait behind its own equiv/build
        self.h = slots.hold(GAME_CPU, os.environ.get("LR2_RT_CLASS", "game"), timeout=SLOT_WAIT + 600)
        self.h.__enter__()
        self.wait = time.time() - t0
        return self

    def __exit__(self, *exc):
        return self.h.__exit__(*exc)


SLOTS = int(os.environ.get("RT_SLOTS", "8"))
SLOT_WAIT = int(os.environ.get("RT_SLOT_WAIT", "1800"))
HISTORY = RTDIR / "history.jsonl"
DEFAULT_TIMEOUT = 15
# Game command line for every launch: windowed, so the desktop stays usable and screenshots work.
GAME_ARGS = os.environ.get("LR2_GAME_ARGS", "/windowed").split()
# Screenshot spec for lr2hook's Present tap ("5,12.5,30" seconds or "every:N"); set by --shots.
SHOTS = os.environ.get("LR2HOOK_SHOTS", "")
# Game-state check at the timeout (launcher --probe; "A" = dword at A, "A>OFF" = dword at [A]+OFF) and the values
# a pass requires ("0x554450=4"): a run that is alive but did not get there is a FAIL with outcome NOT-REACHED.
PROBE = ""
EXPECT = []
# State trace (rt4, tools/rtstate.py): spec text ("name expr [count]" lines) and the frame interval; when set, every
# launch writes trace.txt (lr2hook Present tap) and the result carries its path in r["trace"].
TRACE = ""
TRACE_EVERY = 1


def die(msg, code=2):
    print(f"rt: {msg}")
    sys.exit(code)


# ---------------------------------------------------------------- symbols
class Syms:
    """Address -> owner, for the game (functions.csv + table) and the DLL (table + map)."""

    def __init__(self):
        tbl = BDIR / "lr2hook.tbl"
        if not tbl.exists():
            die("no build-hook/lr2hook.tbl: run `tools/rt.sh build` first")
        text = tbl.read_text()
        # result-cache identity: the table (it carries the DLL timestamp) plus the launcher
        h = hashlib.sha1(text.encode())
        h.update(str((BDIR / "lr2launch.exe").stat().st_mtime).encode())
        self.stamp = h.hexdigest()[:16]
        self.fn = {}  # orig -> (kind, rva, hookable, size, unit, name)
        for line in text.splitlines():
            p = line.split()
            if not p:
                continue
            if p[0] in "FSC":
                if p[0] == "F":  # F has the prologue-length field before the unit
                    p = p[:5] + p[6:]
                self.fn[int(p[1], 16)] = (p[0], int(p[2], 16), p[3] == "1", int(p[4], 16), p[5],
                                          p[6] if len(p) > 6 else "?")
        self.ostarts, self.osizes, self.onames = [], [], []
        with open(SHARED / "ghidra_out2" / "functions.csv", newline="") as fh:
            for row in csv.DictReader(fh):
                self.ostarts.append(int(row["address"], 16))
                self.osizes.append(int(row["size"]))
                self.onames.append(row["name"])
        order = sorted(range(len(self.ostarts)), key=lambda i: self.ostarts[i])
        self.ostarts = [self.ostarts[i] for i in order]
        self.osizes = [self.osizes[i] for i in order]
        self.onames = [self.onames[i] for i in order]
        self.ours = sorted((rva, size, orig) for orig, (k, rva, h, size, u, n) in self.fn.items())
        self.ours_starts = [o[0] for o in self.ours]
        self.map = []
        mp = BDIR / "lr2hook.map"
        if mp.exists():
            pat = re.compile(r"^\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f?\s*(\S+)?")
            for line in mp.read_text(errors="replace").splitlines():
                m = pat.match(line)
                if m:
                    self.map.append((int(m.group(2), 16) - 0x10000000, m.group(1), m.group(3) or ""))
            self.map.sort()
        self.map_starts = [m[0] for m in self.map]
        self._exe = None
        self._dll = None

    def units(self, hookable_only=True):
        out = {}
        for orig, (k, rva, h, size, u, n) in sorted(self.fn.items()):
            if k == "F" and (h or not hookable_only):
                out.setdefault(u, []).append(orig)
        return out

    def orig_owner(self, a):
        i = bs.bisect_right(self.ostarts, a) - 1
        if i < 0 or a >= self.ostarts[i] + max(self.osizes[i], 1):
            return None
        s = self.ostarts[i]
        e = self.fn.get(s)
        if e and e[0] == "F":
            return f"{s:#x} {e[5]} ({e[4]}{'' if e[2] else ', not hookable'}) +{a - s:#x}"
        return f"{s:#x} {self.onames[i]} (original{', ' + e[4] + ' stub' if e else ''}) +{a - s:#x}"

    def dll_owner(self, a, base):
        rva = a - base
        i = bs.bisect_right(self.ours_starts, rva) - 1
        if i >= 0 and rva < self.ours[i][0] + max(self.ours[i][1], 1):
            orig = self.ours[i][2]
            e = self.fn[orig]
            return f"OURS {e[5]} ({e[4]}, orig {orig:#x}) +{rva - self.ours[i][0]:#x}"
        j = bs.bisect_right(self.map_starts, rva) - 1
        if j >= 0:
            return f"OURS {self.map[j][1]} ({self.map[j][2]}) +{rva - self.map[j][0]:#x}"
        return None

    def owner(self, a, base):
        if 0x401000 <= a < 0x530000:
            return self.orig_owner(a) or f"{a:#x} (game, no function)"
        if base and base <= a < base + 0x2000000:
            return self.dll_owner(a, base) or f"{a:#x} (dll)"
        return f"{a:#x} (outside game and dll)"

    def code_bytes(self, a, base, n=8):
        """n bytes before address a (to check that a return address follows a call)."""
        if 0x401000 <= a < 0x530000:
            if self._exe is None:
                import pefile
                pe = pefile.PE(str(SHARED / "iso" / "install" / "LEGO Racers 2.exe"), fast_load=True)
                self._exe = bytes(pe.get_memory_mapped_image())
            img, off = self._exe, a - 0x400000
        else:
            if self._dll is None:
                import pefile
                pe = pefile.PE(str(BDIR / "lr2hook.dll"), fast_load=True)
                self._dll = bytes(pe.get_memory_mapped_image())
            img, off = self._dll, a - base
        return img[off - n:off] if n <= off <= len(img) else b""

    def is_return(self, a, base):
        b = self.code_bytes(a, base)
        if len(b) < 8:
            return False
        if b[-5] == 0xE8:
            return True
        for k in (2, 3, 6, 7):  # call r/m32: FF /2 with 0, 1, 4, 5 bytes of modrm tail
            if b[-k] == 0xFF and (b[-k + 1] & 0x38) == 0x10:
                return True
        return False


# ---------------------------------------------------------------- lists
def unit_key(u):
    """a unit as the hook table spells it: "Lego Wheel.cpp", Lego_Wheel.cpp or a pre-rename name -> Lego_Wheel.cpp"""
    return lr2paths.unit_name(u).replace(" ", "_") if u.lower().endswith((".cpp", ".h")) else u


def read_known_bad():
    out = []
    if KNOWN_BAD.exists():
        for line in KNOWN_BAD.read_text().splitlines():
            t = line.split("#", 1)
            item = unit_key(t[0].strip())
            if item:
                out.append((item, t[1].strip() if len(t) > 1 else ""))
    # (tools16) LR2_RT_DENY=0xADDR[,unit.cpp,...]: extra known-bad items for this invocation only (scenario --deny,
    # or a bisect that must look past a crash already found)
    out += [(x.strip(), "LR2_RT_DENY") for x in os.environ.get("LR2_RT_DENY", "").split(",") if x.strip()]
    return out


def list_text(default, allow=(), deny=(), known_bad=False, except_items=()):
    lines = [f"default {default}"]
    lines += [f"allow {x}" for x in allow]
    if known_bad:
        lines += [f"deny {x}" for x, _ in read_known_bad() if x not in except_items]
    lines += [f"deny {x}" for x in deny]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- one launch
def parse_result(path):
    r = {"windows": [], "hits": {}, "exc": [], "msgs": [], "outcome": "NONE", "samples": [], "laststack": []}
    if not path.exists():
        return r
    for line in path.read_text(errors="replace").splitlines():
        p = line.split(" ", 1)
        k, rest = p[0], p[1] if len(p) > 1 else ""
        if k == "outcome":
            r["outcome"] = rest
        elif k in ("exitcode", "dllbase"):
            r[k] = int(rest, 16)
        elif k in ("elapsed_ms", "stage", "hooks", "exceptions", "msgboxes", "messages", "slotwait_ms", "cpu_ms",
                   "launcher_cpu_ms", "frames"):
            r[k] = int(rest)
        elif k == "window":
            r["windows"].append(rest)
        elif k == "hit":
            a, n = rest.split()
            r["hits"][int(a, 16)] = int(n)
        elif k == "exc":
            t = rest.split()
            e = {"code": int(t[2], 16), "eip": int(t[4], 16), "info0": int(t[6], 16), "info1": int(t[7], 16),
                 "unhandled": t[9] == "1"}
            i = 12
            while i < len(t) and t[i] != "stack":
                e[t[i]] = int(t[i + 1], 16)
                i += 2
            e["stack"] = [int(x, 16) for x in t[i + 1:]]
            r["exc"].append(e)
        elif k == "msgbox":
            r["msgbox"] = rest
        elif k == "msg":
            r["msgs"].append(rest.split(" ", 1)[1] if " " in rest else rest)
        elif k == "sample":
            ms, eip = rest.split()
            r["samples"].append((int(ms), int(eip, 16)))
        elif k == "laststack":
            r["laststack"] = [int(x, 16) for x in rest.split()]
        elif k == "shot":
            r["shot"] = rest
        elif k == "probe":
            e, v = rest.rsplit(" ", 1)
            r.setdefault("probe", {})[e] = None if v == "?" else int(v, 16)
        elif k == "stop":  # (perfA) fixed-step frame-count stop: REACHED / STALLED / WALL-TIMEOUT, stop frame
            t = rest.split()
            r["stop"] = t[0]
            r["stop_frame"] = int(t[1])
        elif k == "close":  # launcher --close: state, exit code, ms, exceptions recorded before the close
            t = rest.split()
            r["close"] = {"state": t[0], "code": int(t[1], 16), "ms": int(t[2]), "exc": int(t[3])}
    if "close" in r:  # exception slots filled during the close (8 slots; the last one is overwritten when full)
        n0, n = r["close"]["exc"], r.get("exceptions", 0)
        for i, e in enumerate(r["exc"]):
            e["at_close"] = i >= n0 or (n0 >= len(r["exc"]) and i == len(r["exc"]) - 1 and n > n0)
    return r


def expect_ok(r):
    """All EXPECT conditions hold for the probed values ("expr=value" / "expr!=value")."""
    for cond in r.get("expect", []):
        neg = "!=" in cond
        e, v = cond.split("!=" if neg else "=", 1)
        got = r.get("probe", {}).get(e)
        if got is None or (got == int(v, 0)) == neg:
            return False
    return True


def verdict(r):
    """pass = alive at the timeout, the game window visible, no dialog box up, no unhandled exception
    (exceptions during the clean-close phase are reported separately as EXIT-CRASH)."""
    if r.get("stop") == "STALLED" and r["outcome"] == "ALIVE":  # (perfA) frames stopped advancing: a hang
        r["outcome"] = "STALLED"
        return "fail"
    if r.get("stop") == "WALL-TIMEOUT" and r["outcome"] == "ALIVE" and not r.get("frames"):  # never presented
        r["outcome"] = "NO-FRAMES"  # a frame: a hang in start-up (STALLED needs a first frame)
        return "fail"
    if r.get("stop") == "WALL-TIMEOUT" and r["outcome"] == "ALIVE":  # still running, too slowly: no verdict
        r["outcome"] = "TOO-SLOW"
        return "error"
    game_win = any(" Saracen II visible " in w for w in r["windows"])
    dialog = any(" #32770 visible " in w for w in r["windows"])
    if r["outcome"] == "ALIVE" and game_win and not dialog and not any(e["unhandled"] and not e.get("at_close")
                                                                        for e in r["exc"]):
        if not expect_ok(r):
            r["outcome"] = "NOT-REACHED"
            return "fail"
        return "pass"
    if r["outcome"] in ("ALIVE", "CRASH", "EXIT", "RTERR"):
        return "fail"
    return "error"


def bmp_to_png(bmp, png, scale=2):
    """Pure-python 24-bit BMP -> downscaled PNG (no PIL in the venv)."""
    d = bmp.read_bytes()
    off, w, h = struct.unpack_from("<I", d, 10)[0], *struct.unpack_from("<ii", d, 18)
    stride = (w * 3 + 3) & ~3
    ow, oh = w // scale, abs(h) // scale
    raw = bytearray()
    for y in range(oh):
        sy = (abs(h) - 1 - y * scale) if h > 0 else y * scale
        row = d[off + sy * stride: off + sy * stride + w * 3]
        raw.append(0)
        for x in range(ow):
            b, g, rr = row[x * scale * 3: x * scale * 3 + 3]
            raw += bytes((rr, g, b))

    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    png.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", ow, oh, 8, 2, 0, 0, 0))
                    + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def env_key_text():
    """The LR2HOOK_* / LR2LAUNCH_* environment as part of a cache key; a file named by LR2HOOK_AUTOSTEER counts by
    its content (rt7: tuning the waypoint file must not hit stale results)."""
    env = " ".join(f"{k}={v}" for k, v in sorted(os.environ.items()) if k.startswith(("LR2HOOK_", "LR2LAUNCH_")))
    steer = os.environ.get("LR2HOOK_AUTOSTEER")
    if steer:
        try:
            env += " steer=" + hashlib.sha1(Path(steer).read_bytes()).hexdigest()[:12]
        except OSError:
            pass
    return env + saves_key() + actions_key() + d3d_key()


# (rt10) Save fixtures: LR2_SAVES=<name> (a scenario's env) = the directory $LR2_SHARED/build-hook/rtsaves/<name>/ holding
# a GameSave (+ LR2.cfg). Every launch gets a private copy as <docs>/Games/LEGO Racers 2/Saved Games/ (<docs> = build-hook/rtd/<id>, short: see saves_env) and
# lr2hook / lr2tap answer the game's "My Documents" query with <docs> (LR2HOOK_DOCS): the scenario starts from
# that saved game (CONTINUE GAME), every launch reads the same bytes, and nothing the game saves reaches the user's
# documents. Fixtures are local-only (a player's save: never committed); a missing fixture stops the run.
SAVES_DIR = SHARED / "build-hook" / "rtsaves"


def saves_fixture():
    name = os.environ.get("LR2_SAVES")
    if not name:
        return None
    d = SAVES_DIR / name
    if not (d / "GameSave").is_file():
        die(f"save fixture {d} has no GameSave (local-only: see notes/workers/rt10.md for how it was made)")
    return d


def saves_key():
    d = saves_fixture()
    if not d:
        return ""
    h = hashlib.sha1()
    for f in sorted(d.iterdir()):
        if f.is_file():
            h.update(f.name.encode() + b"\0" + f.read_bytes())
    return " saves=" + h.hexdigest()[:12]


def actions_key():
    """(rt10) LR2HOOK_ACTIONS (scripted teleports, hook/hookmain.cpp) counts by its content."""
    act = os.environ.get("LR2HOOK_ACTIONS")
    if not act:
        return ""
    try:
        return " actions=" + hashlib.sha1(Path(act).read_bytes()).hexdigest()[:12]
    except OSError:
        return " actions=missing"


def saves_env(rd, env):
    """Per-launch copy of the save fixture (if any) + LR2HOOK_DOCS in the launch environment."""
    d = saves_fixture()
    if not d:
        return
    # A SHORT directory: the game builds "<docs>\Games\LEGO Racers 2\Saved Games\LR2.cfg" in a 128-byte buffer
    # (0x40a7d0 callers; cLR2App's constructor at start-up) - a docs dir under the run directory (~90 chars) overflowed
    # it and crashed our exe in its static initialisers (rt10). Here: $LR2_SHARED/build-hook/rtd/<8 hex> (~45 chars).
    import time
    root = SAVES_DIR.parent / "rtd"
    root.mkdir(parents=True, exist_ok=True)
    for old in root.iterdir():  # leftovers of earlier launches (a day old): bounded size
        try:
            if time.time() - old.stat().st_mtime > 86400:
                shutil.rmtree(old, ignore_errors=True)
        except OSError:
            pass
    docs = root / hashlib.sha1(str(rd).encode()).hexdigest()[:8]
    shutil.rmtree(docs, ignore_errors=True)
    sg = docs / "Games" / "LEGO Racers 2" / "Saved Games"
    if len(str(sg / "LR2.cfg")) > 120:
        die(f"save fixture docs path too long for the game's 128-byte path buffer: {sg}")
    sg.mkdir(parents=True, exist_ok=True)
    for f in d.iterdir():
        if f.is_file():
            shutil.copyfile(f, sg / f.name)
    (rd / "docs.txt").write_text(str(docs) + "\n")
    env["LR2HOOK_DOCS"] = str(docs)


REFRESH_REF = os.environ.get("RT_REFRESH_REF") == "1"
# (perfA) fixed-step runs end at a FRAME COUNT (game time) instead of a wall-clock timeout: timeout s of game time =
# timeout * 1e6 / step frames. The wall clock is only a safety cap (RT_WALL_FACTOR x + 60 s): a run still presenting
# frames at the cap is TOO-SLOW (no verdict), one whose frames stop for 90 s is STALLED (a hang: fail), one that never
# presented a frame by the cap is NO-FRAMES (fail).
# RT_WALLCLOCK=1 restores the old behaviour (fixed-step clock, wall-clock timeout).
WALL_FACTOR = float(os.environ.get("RT_WALL_FACTOR", "8"))


FRAMES = None  # explicit frame budget (--frames, or the scenario's FIXED_FRAMES); None = timeout s of game time


def frame_stop(timeout):
    """-> (stop frame or None, wall-clock timeout in s for the launcher)."""
    step = os.environ.get("LR2HOOK_FIXEDSTEP")
    if not step or os.environ.get("RT_WALLCLOCK") == "1":
        return None, timeout
    us = int(float(step))
    if us <= 0:
        return None, timeout
    stop = FRAMES or max(1, int(round(timeout * 1e6 / us)))
    game_s = stop * us / 1e6
    return stop, int(max(timeout, game_s) * WALL_FACTOR + 60)


def _now():
    import time
    return time.time()


def perf_log(tag, r, wait_s, run_s, cached=None):
    """(perfA) one line per launch (or cache hit) to $LR2_RT_PERFLOG (tools/rtgate.py sets it): where the time and
    the CPU went. wait = CPU-budget wait in rt.py; slotwait = the launcher's game-slot wait; cpu = game process user +
    kernel CPU; launcher_cpu = lr2launch's own."""
    path = os.environ.get("LR2_RT_PERFLOG")
    if not path:
        return
    row = {"tag": tag, "pid": os.getpid(), "exe": r.get("exe", "orig"), "verdict": r.get("verdict"),
           "outcome": r.get("outcome"), "cached": cached, "wait_s": round(wait_s, 1), "run_s": round(run_s, 1),
           "elapsed_ms": r.get("elapsed_ms"), "slotwait_ms": r.get("slotwait_ms"), "cpu_ms": r.get("cpu_ms"),
           "launcher_cpu_ms": r.get("launcher_cpu_ms"), "frames": r.get("frames"), "stop": r.get("stop"),
           "fixed_step": os.environ.get("LR2HOOK_FIXEDSTEP"), "zero": zero_hooks(r.get("list", ""))}
    if cached:
        row.update(wait_s=0, run_s=0, cpu_ms=0, launcher_cpu_ms=0, slotwait_ms=0, elapsed_ms=0)
    with open(path, "a") as fh:
        fh.write(json.dumps(row) + "\n")


def cache_key(syms, text, timeout, nodll=False, args_game=None):
    args_game = GAME_ARGS if args_game is None else args_game
    env = env_key_text()
    return hashlib.sha1(f"{syms.stamp}|{timeout}|{nodll}|{' '.join(args_game)}|{env}|{text}".encode()).hexdigest()[:16]


# ---------------------------------------------------------------- shared reference cache (perfA)
# Zero-hook launches of the ORIGINAL run none of our code: the game is patched only by lr2hook's taps. So their
# result depends on the game exe, the harness (tap/launcher sources), and the launch inputs (args, keys, clock, probe,
# trace spec, screenshots, timeout / stop frame) - not on the hook build. They are cached machine-wide here, shared by
# every worktree, keyed on all of those; a change in any part makes a new key (automatic invalidation).
# `--refresh-ref` (env RT_REFRESH_REF=1) relaunches them. The key must be complete: a stale reference would let a
# zero-divergence check pass silently.
REF_DIR = SHARED / "build-hook" / "rtref"
REF_SOURCES = ("hook/hookmain.cpp", "hook/nulld3d8.cpp", "hook/nulld3d8.h", "hook/rtshared.h", "hook/launcher.cpp", "hook/CMakeLists.txt", "cmake/lr2_libs.cmake",
               "tools/hook_gen.py", "tools/hook_build.sh")
_ref_ident = {}


HARNESS_STAMP = BDIR / "harness.stamp"


def source_hash():
    """Hash of the harness sources now (rt.sh build stamps it into build-hook/harness.stamp)."""
    h = hashlib.sha1()
    for f in REF_SOURCES:
        try:
            h.update(f.encode() + b"\0" + (ROOT / f).read_bytes().replace(b"\r\n", b"\n"))
        except OSError:
            h.update(f.encode() + b"\0missing")
    return h.hexdigest()[:16]


def _built_files():
    return [BDIR / "lr2hook.dll", BDIR / "lr2launch.exe"]


def write_harness_stamp(src):
    """After a successful build: the source hash the build compiled + the mtimes of the DLL and launcher it made."""
    HARNESS_STAMP.write_text(json.dumps({"src": src, "built": [f.stat().st_mtime for f in _built_files()]}))


def _game_inputs():
    """What else a zero-hook run reads: the game exe (bytes), the install dir (names / sizes / mtimes), the saved
    settings and saves under My Documents (sb2: the saved texture detail changes the picture), the registry key."""
    h = hashlib.sha1()
    try:
        h.update(hashlib.sha1(Path(GAME).read_bytes()).digest())
        for f in sorted(Path(GAME).parent.iterdir()):
            st = f.stat()
            h.update(f"{f.name}|{st.st_size}|{int(st.st_mtime)}\n".encode())
    except OSError:
        h.update(b"no game exe")
    try:
        import ctypes
        buf = ctypes.create_unicode_buffer(260)
        ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, buf)  # CSIDL_PERSONAL
        docs = Path(buf.value) / "Games" / "LEGO Racers 2"
        for f in sorted(docs.rglob("*")):
            if f.is_file():
                h.update(str(f.relative_to(docs)).encode() + b"\0" + f.read_bytes())
    except OSError:
        h.update(b"no documents dir")
    try:
        import winreg
        for root, name in ((winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\LEGO media\games\LEGO Racers 2"),
                           (winreg.HKEY_CURRENT_USER, r"Software\LEGO media\games\LEGO Racers 2")):
            try:
                k = winreg.OpenKey(root, name, 0, winreg.KEY_READ | winreg.KEY_WOW64_32KEY)
            except OSError:
                h.update(b"no key")
                continue
            i = 0
            while True:
                try:
                    v = winreg.EnumValue(k, i)
                except OSError:
                    break
                h.update(repr(v).encode())
                i += 1
    except ImportError:
        pass
    return h.hexdigest()[:16]


def harness_hash():
    """Identity of what a zero-hook run executes besides the launch inputs: the harness as BUILT (the source hash
    stamped by the last successful `rt.sh build`, valid only while the DLL / launcher are the files that build made)
    + the game's own inputs. None = unknown (hook_build.sh run directly, files replaced): no shared caching."""
    if "h" not in _ref_ident:
        h = None
        try:
            st = json.loads(HARNESS_STAMP.read_text())
            if st.get("built") == [f.stat().st_mtime for f in _built_files()]:
                h = f"{st['src']}-{_game_inputs()}"
        except (OSError, ValueError, KeyError):
            pass
        _ref_ident["h"] = h
    return _ref_ident["h"]


def zero_hooks(text):
    """The list enables nothing (default deny, no allow line) -> the run executes only original code."""
    lines = [l.strip() for l in text.splitlines() if l.strip()]
    return "default deny" in lines and not any(l.startswith("allow") or l == "default allow" for l in lines)


def ref_key(text, timeout, args_game, extra):
    """Shared-cache key of a zero-hook launch: harness + exe + every launch input (deny lines and the DLL build
    do not matter with nothing enabled; `#` comment lines separate repeats and stay in)."""
    norm = "\n".join(l for l in text.splitlines() if l.startswith("#") or l.startswith("default"))
    env = " ".join(f"{k}={v}" for k, v in sorted(os.environ.items())
                   if k.startswith(("LR2HOOK_", "LR2LAUNCH_")) and k not in ("LR2HOOK_AUTOSTEER", "LR2HOOK_ACTIONS"))
    steer = os.environ.get("LR2HOOK_AUTOSTEER")
    if steer:
        try:
            env += " steer=" + hashlib.sha1(Path(steer).read_bytes()).hexdigest()
        except OSError:
            env += " steer=missing"
    env += saves_key() + actions_key() + d3d_key()
    ident = f"v1|{harness_hash()}|{timeout}|{' '.join(args_game)}|{env}|{norm}|{extra}|{PROBE}|{EXPECT}|{TRACE}|{TRACE_EVERY}"
    return "ref-" + hashlib.sha1(ident.encode()).hexdigest()[:20]


def ref_put(key, r):
    """Store a zero-hook result with its trace / captures copied next to it (run dirs get pruned)."""
    d = REF_DIR / key
    tmp = REF_DIR / f"{key}.{os.getpid()}.{threading.get_ident()}.tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True, exist_ok=True)
    r = dict(r)
    for k in ("shots", "traces"):
        if r.get(k):
            out = []
            for f in r[k]:
                shutil.copy2(f, tmp / Path(f).name)
                out.append(str(d / Path(f).name))
            r[k] = out
    if r.get("trace"):
        shutil.copy2(r["trace"], tmp / "state.trace.txt")
        r["trace"] = str(d / "state.trace.txt")
    (tmp / "result.json").write_text(json.dumps({k: v for k, v in r.items() if k != "cached"}))
    shutil.rmtree(d, ignore_errors=True)
    try:
        os.replace(tmp, d)
    except OSError:  # another process stored the same key meanwhile: theirs is as good
        shutil.rmtree(tmp, ignore_errors=True)
    return r


def ref_get(key):
    r = cache_get(key, REF_DIR / key / "result.json")
    if r and all(Path(f).exists() for f in r.get("shots", []) + r.get("traces", []) + ([r["trace"]] if r.get("trace") else [])):
        r["ref_cached"] = True
        return r
    return None


def cache_get(key, f=None):
    f = f or CACHE_DIR / f"{key}.json"
    try:
        r = json.loads(f.read_text())
    except (OSError, ValueError):
        return None
    r["cached"] = True
    r["hits"] = {int(k): v for k, v in r["hits"].items()}
    return r


class ref_lock:
    """(perfA) one process computes a missing shared reference; the others wait for it instead of launching the
    same zero-hook runs again (two gates on a cold cache doubled the reference launches). Lock = a file created
    exclusively, holding the pid; a dead holder's or > 1 h old lock is taken over."""

    def __init__(self, name):
        self.path = REF_DIR / f"{name}.lock"

    def __enter__(self):
        import time
        REF_DIR.mkdir(parents=True, exist_ok=True)
        said = False
        while True:
            try:
                fd = os.open(self.path, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
                os.write(fd, str(os.getpid()).encode())
                os.close(fd)
                return self
            except FileExistsError:
                try:
                    pid = int(self.path.read_text() or 0)
                    old = time.time() - self.path.stat().st_mtime > 3600
                except (OSError, ValueError):
                    pid, old = 0, False
                sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
                import slots
                if old or (pid and not slots.pid_alive(pid)):
                    try:
                        self.path.unlink()
                    except OSError:
                        pass
                    continue
                if not said:
                    print(f"rt: waiting for another process computing the reference {self.path.stem}", flush=True)
                    said = True
                time.sleep(2)

    def __exit__(self, *exc):
        try:
            self.path.unlink()
        except OSError:
            pass


def cache_put(key, r):
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    tmp = CACHE_DIR / f"{key}.{os.getpid()}.{threading.get_ident()}.tmp"
    tmp.write_text(json.dumps({k: v for k, v in r.items() if k != "cached"}))
    os.replace(tmp, CACHE_DIR / f"{key}.json")


def prune_runs(keep=150):
    try:
        dirs = sorted(RUNS.iterdir(), key=lambda d: d.stat().st_mtime)
    except OSError:
        return
    for d in dirs[:-keep]:
        shutil.rmtree(d, ignore_errors=True)


_seq = [0]
_seq_lock = threading.Lock()
_disc = [None]


def disc_state():
    """The game's CD check (0x40a6d0): registry HKLM\\SOFTWARE\\LEGO media\\games\\LEGO Racers 2 `CDpath`, then
    `<CDpath>\\language\\export.Swe` must exist on a CD-ROM drive. Returns (ok, message)."""
    if _disc[0] is None:
        import ctypes
        import winreg
        try:
            k = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\LEGO media\games\LEGO Racers 2", 0,
                               winreg.KEY_READ | winreg.KEY_WOW64_32KEY)
            cd = winreg.QueryValueEx(k, "CDpath")[0]
        except OSError:
            _disc[0] = (False, "DISC CHECK WILL FAIL: no CDpath in the registry (game not installed?)")
            return _disc[0]
        root = cd.rstrip("\\")[:2] + "\\"
        f = Path(cd.rstrip("\\") + "\\language\\export.Swe")
        if not f.exists():
            _disc[0] = (False, f"DISC NOT MOUNTED: {f} missing; the game will wait at the CD check. Mount your "
                               "disc image (PowerShell: Mount-DiskImage -ImagePath '<path>\\LEGO Racers 2.iso') "
                               f"so that it appears as {cd}")
        elif ctypes.windll.kernel32.GetDriveTypeW(root) != 5:  # DRIVE_CDROM
            _disc[0] = (False, f"DISC CHECK WILL FAIL: {root} is not a CD-ROM drive")
        else:
            _disc[0] = (True, f"disc: {cd} mounted")
    return _disc[0]


_OURS = {}


def _ours():
    """Standalone build (tools/sb.py): our exe, its symbols and data map (built once per process)."""
    if not _OURS:
        import sb
        if not (sb.SBDIR / "lr2tap.dll").exists() or not (sb.SBDIR / "lr2launch.exe").exists():
            sb.cmd_build(None)
        _OURS.update(sb=sb, syms=sb.OursSyms(), data=sb.DataMap())
        (sb.SBDIR / "lr2tap.syms").write_text(sb.tap_syms(_OURS["syms"]))
    return _OURS


def _ours_trace(spec):
    """Trace spec lines `name expr count` with original addresses -> our exe's addresses."""
    dm = _ours()["data"]
    out = []
    for line in spec.splitlines():
        p = line.split()
        if len(p) >= 2:
            p[1] = dm.translate_expr(p[1])
        out.append(" ".join(p))
    return "\n".join(out) + "\n"


def _launch1(syms, text, timeout, tag="run", shot=False, nodll=False, use_cache=True, args_game=None, keys=None,
           close=None, shots=None, exe="orig", shared_ref=False, _locked=False):
    """exe="ours": run OUR standalone exe (build/LEGORacers2.exe; cwd = the install dir) with lr2tap.dll (taps only,
    tools/sb.py) instead of the original with lr2hook.dll; the list text is ignored, probe / trace addresses are
    translated to ours through the GLOBAL annotations (sb.DataMap)."""
    if exe == "ours":
        return _launch_ours(timeout, tag, shot, use_cache, args_game, keys, close, shots)
    """One launch with the given list text -> result dict. Cached by (table, list, timeout, args, env).
    Thread-safe: every launch has its own directory under build-hook/rt/runs/, the launcher waits for a
    free machine-wide game slot (RT_SLOTS). close=S: at the timeout close the game normally (WM_CLOSE) and
    wait S seconds before killing it (result "close" = CLEAN / EXIT-CRASH / HANG)."""
    RTDIR.mkdir(parents=True, exist_ok=True)
    stop, wall = frame_stop(timeout)
    key = cache_key(syms, text, timeout, nodll, args_game) + ("" if keys is None else "-" + hashlib.sha1(keys.encode()).hexdigest()[:8])
    if close is not None:
        key += f"-close{close}"
    if shots:  # screenshots / draw traces (tools/rtvisual.py): part of the key; a hit needs its files
        key += "-v" + hashlib.sha1(json.dumps(shots, sort_keys=True).encode()).hexdigest()[:8]
    if PROBE or EXPECT:
        key += "-p" + hashlib.sha1((PROBE + "|" + ",".join(EXPECT)).encode()).hexdigest()[:8]
    if TRACE:
        key += "-t" + hashlib.sha1(f"{TRACE}|{TRACE_EVERY}".encode()).hexdigest()[:8]
    if stop:
        key += f"-sf{stop}"
    rkey = None
    if (use_cache or shared_ref) and stop and zero_hooks(text) and not nodll and not shot and not SHOTS \
            and harness_hash():
        # (perfA) zero hooks, deterministic clock: the machine-wide reference cache (any worktree's run of the same
        # inputs counts). Real-time runs are samples, not references: never shared. use_cache=False skips it unless
        # the caller asks for a reference explicitly (shared_ref=True: rtvisual.reference, statediff's zero runs).
        rkey = ref_key(text, timeout, list(GAME_ARGS if args_game is None else args_game),
                       f"{keys}|{close}|{json.dumps(shots, sort_keys=True)}|{stop}")
        if not REFRESH_REF:
            r = ref_get(rkey)
            if r:
                perf_log(tag, r, 0.0, 0.0, cached="ref")
                return r
        if not _locked:
            with ref_lock(rkey):
                if not REFRESH_REF:  # computed by the process we waited for?
                    r = ref_get(rkey)
                    if r:
                        perf_log(tag, r, 0.0, 0.0, cached="ref")
                        return r
                return _launch1(syms, text, timeout, tag, shot, nodll, use_cache, args_game, keys, close, shots, exe,
                                shared_ref, _locked=True)
    if use_cache and not shot and not SHOTS:
        r = cache_get(key)
        if r and all(Path(f).exists() for f in r.get("shots", []) + r.get("traces", [])):
            perf_log(tag, r, 0.0, 0.0, cached="tree")
            return r
    with _seq_lock:
        _seq[0] += 1
        n = _seq[0]
    rd = RUNS / f"{datetime.datetime.now():%H%M%S}-{tag}-{os.getpid()}-{n}"
    rd.mkdir(parents=True, exist_ok=True)
    lst, log, res, bmp = rd / "list.txt", rd / "lr2hook.log", rd / "result.txt", rd / "shot.bmp"
    lst.write_text(text)
    env = dict(os.environ, LR2HOOK_LIST=str(lst), LR2HOOK_LOG=str(log), LR2HOOK_TABLE=str(BDIR / "lr2hook.tbl"))
    if keys is not None:
        env["LR2HOOK_KEYS"] = keys  # per launch (parallel probes with different scripts)
    saves_env(rd, env)
    if shots:  # screenshots (time points, bursts) and draw-call traces: tools/rtvisual.py
        import rtvisual
        env.update(rtvisual.shot_env(shots, rd))
    elif SHOTS:  # back-buffer screenshots by lr2hook's Present tap (shot-<ms>-0.bmp in the run dir)
        env["LR2HOOK_SHOTS"] = SHOTS
        env["LR2HOOK_SHOTDIR"] = str(rd)
    if TRACE:  # rt4 state trace
        (rd / "trace.spec").write_text(TRACE)
        env.update(LR2HOOK_TRACE=str(rd / "trace.spec"), LR2HOOK_TRACEOUT=str(rd / "trace.txt"),
                   LR2HOOK_TRACE_EVERY=str(TRACE_EVERY))
    if stop:
        env["LR2HOOK_STOPFRAME"] = str(stop)
    cmd = [str(BDIR / "lr2launch.exe"), "--timeout", str(wall), "--result", str(res), "--lockwait",
           str(SLOT_WAIT), "--slots", str(SLOTS)]
    if PROBE:
        cmd += ["--probe", PROBE]
    if shot:
        cmd += ["--shot", str(bmp)]
    if close is not None:
        cmd += ["--close", str(close)]
    if nodll:
        cmd.append("--nodll")
    cmd.append(GAME)
    cmd += list(GAME_ARGS if args_game is None else args_game)
    t0 = _now()
    try:
        with _cpu_hold():
            t1 = _now()
            p = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=wall + SLOT_WAIT + 150)
    except subprocess.TimeoutExpired:
        # the launcher was killed; its job object takes the game down with it
        die("launcher did not return in time (killed; its job object kills the game)")
    (rd / "launcher.txt").write_text(p.stdout)
    if p.returncode == 3:
        die(f"all {SLOTS} game slots stayed busy for {SLOT_WAIT} s (other agents' launches); try again later")
    if p.returncode != 0:
        die(f"launcher failed (rc {p.returncode}): {p.stdout.strip()[-400:]}")
    if "STILL RUNNING" in p.stdout:
        die("the game was not reaped: " + p.stdout.strip())
    r = parse_result(res)
    r["expect"] = list(EXPECT)
    r["verdict"] = verdict(r)
    r["key"] = key
    r["list"] = text
    r["paths"] = {"result": str(res), "log": str(log), "list": str(lst)}
    if shots:
        import rtvisual
        r["shots"] = rtvisual.collect_shots(rd)
        r["traces"] = sorted(str(f) for f in rd.glob("trace-*.txt"))
    if shot and bmp.exists():
        png = rd / "shot.png"
        try:
            bmp_to_png(bmp, png)
            r["paths"]["shot"] = str(png)
        except (OSError, struct.error, ValueError):
            r["paths"]["shot"] = str(bmp)
        else:
            bmp.unlink()
    found = r.get("shots", [])
    for b in sorted(rd.glob("shot-*.bmp")):
        png = b.with_suffix(".png")
        try:
            bmp_to_png(b, png, scale=1)
        except (OSError, struct.error, ValueError):
            found.append(str(b))
        else:
            b.unlink()
            found.append(str(png))
    if found:
        r["paths"]["shots"] = found
    if TRACE and (rd / "trace.txt").exists():  # kept with the cache entry (run dirs are pruned)
        CACHE_DIR.mkdir(parents=True, exist_ok=True)
        tr = CACHE_DIR / f"{key}.trace.txt"
        shutil.copyfile(rd / "trace.txt", tr)
        r["trace"] = str(tr)
    if r["verdict"] in ("pass", "fail"):  # harness errors are never cached
        cache_put(key, r)
    if rkey and r["verdict"] == "pass" and not device_failed(r) and (
            not (shots or {}).get("scene_draws") or r.get("shots") or r.get("traces")):
        r = ref_put(rkey, r)  # only good references are shared (a failed zero-hook run is a harness problem)
    perf_log(tag, r, t1 - t0, _now() - t1)
    prune_runs()
    with open(HISTORY, "a") as fh:
        fh.write(json.dumps({"time": datetime.datetime.now().isoformat(timespec="seconds"), "tag": tag,
                             "verdict": r["verdict"], "outcome": r["outcome"], "hooks": r.get("hooks"),
                             "hit": len(r["hits"]), "list": text.replace("\n", "; ")[:300]}) + "\n")
    return r



def _launch_ours(timeout, tag, shot, use_cache, args_game, keys, close, shots):
    o = _ours()
    sb = o["sb"]
    RTDIR.mkdir(parents=True, exist_ok=True)
    args_game = list(GAME_ARGS if args_game is None else args_game)
    env_key = env_key_text()
    ident = f"ours|{sb.EXE.stat().st_mtime}|{(sb.SBDIR / 'lr2tap.dll').stat().st_mtime}|{timeout}|{' '.join(args_game)}|{env_key}|{keys}|{close}|{json.dumps(shots, sort_keys=True)}|{PROBE}|{EXPECT}|{TRACE}|{TRACE_EVERY}|{frame_stop(timeout)[0]}"
    key = "ours-" + hashlib.sha1(ident.encode()).hexdigest()[:16]
    if use_cache and not shot and not SHOTS:
        r = cache_get(key)
        if r and all(Path(f).exists() for f in r.get("shots", []) + r.get("traces", [])):
            perf_log(tag, r, 0.0, 0.0, cached="tree")
            return r
    with _seq_lock:
        _seq[0] += 1
        n = _seq[0]
    rd = RUNS / f"{datetime.datetime.now():%H%M%S}-{tag}-ours-{os.getpid()}-{n}"
    rd.mkdir(parents=True, exist_ok=True)
    log, res = rd / "lr2tap.log", rd / "result.txt"
    env = dict(os.environ, LR2HOOK_LOG=str(log), LR2TAP_SYMS=str(sb.SBDIR / "lr2tap.syms"))
    if keys is not None:
        env["LR2HOOK_KEYS"] = keys
    saves_env(rd, env)
    if shots:
        import rtvisual
        env.update(rtvisual.shot_env(shots, rd))
    elif SHOTS:
        env["LR2HOOK_SHOTS"] = SHOTS
        env["LR2HOOK_SHOTDIR"] = str(rd)
    if os.environ.get("LR2HOOK_AUTOSTEER"):  # (rt7) autosteer's state reads: our exe's addresses
        env["LR2HOOK_STEER_AT"] = o["data"].translate_expr("0x554450;0x554474>0x58;0x554474>0x64>0x140")
    if os.environ.get("LR2HOOK_ACTIONS"):  # (rt10) scripted teleports: our exe's addresses
        env["LR2HOOK_ACT_AT"] = o["data"].translate_expr("0x554450;0x55447c>0x58;0x55447c>0x64;0x53e3c0>0xc")
    if TRACE:
        (rd / "trace.spec").write_text(_ours_trace(TRACE))
        env.update(LR2HOOK_TRACE=str(rd / "trace.spec"), LR2HOOK_TRACEOUT=str(rd / "trace.txt"),
                   LR2HOOK_TRACE_EVERY=str(TRACE_EVERY))
    stop, wall = frame_stop(timeout)
    if stop:
        env["LR2HOOK_STOPFRAME"] = str(stop)
    cmd = [str(sb.SBDIR / "lr2launch.exe"), "--timeout", str(wall), "--result", str(res), "--lockwait",
           str(SLOT_WAIT), "--slots", str(SLOTS), "--cwd", str(sb.INSTALL), "--dll", str(sb.SBDIR / "lr2tap.dll")]
    probe_map = {}
    if PROBE:
        tp = o["data"].translate_expr(PROBE)
        probe_map = dict(zip(tp.split(";"), PROBE.split(";")))
        cmd += ["--probe", tp]
    if shot:
        cmd += ["--shot", str(rd / "shot.bmp")]
    if close is not None:
        cmd += ["--close", str(close)]
    cmd.append(str(sb.EXE))
    cmd += args_game
    t0 = _now()
    try:
        with _cpu_hold():
            t1 = _now()
            p = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=wall + SLOT_WAIT + 150)
    except subprocess.TimeoutExpired:
        die("launcher did not return in time (killed; its job object kills the game)")
    (rd / "launcher.txt").write_text(p.stdout)
    if p.returncode == 3:
        die(f"all {SLOTS} game slots stayed busy for {SLOT_WAIT} s (other agents' launches); try again later")
    if p.returncode != 0:
        die(f"launcher failed (rc {p.returncode}): {p.stdout.strip()[-400:]}")
    r = parse_result(res)
    if not r["exc"]:
        r["exc"] = sb.exc_from_log(log, r["outcome"] == "CRASH")
        r["exceptions"] = len(r["exc"])
    if "probe" in r:  # report under the original expressions (EXPECT is written with original addresses)
        r["probe"] = {probe_map.get(k, k): v for k, v in r["probe"].items()}
    r["exe"] = "ours"
    r["expect"] = list(EXPECT)
    r["verdict"] = verdict(r)
    r["key"] = key
    r["list"] = "# standalone exe\n"
    r["paths"] = {"result": str(res), "log": str(log)}
    if shots:
        import rtvisual
        r["shots"] = rtvisual.collect_shots(rd)
        r["traces"] = sorted(str(f) for f in rd.glob("trace-*.txt"))
    found = r.get("shots", [])
    for b in sorted(rd.glob("shot-*.bmp")):
        png = b.with_suffix(".png")
        try:
            bmp_to_png(b, png, scale=1)
        except (OSError, struct.error, ValueError):
            found.append(str(b))
        else:
            b.unlink()
            found.append(str(png))
    if found:
        r["paths"]["shots"] = found
    if TRACE and (rd / "trace.txt").exists():
        CACHE_DIR.mkdir(parents=True, exist_ok=True)
        tr = CACHE_DIR / f"{key}.trace.txt"
        shutil.copyfile(rd / "trace.txt", tr)
        r["trace"] = str(tr)
    if r["verdict"] in ("pass", "fail"):
        cache_put(key, r)
    perf_log(tag, r, t1 - t0, _now() - t1)
    prune_runs()
    return r


def device_failed(r):
    """The game's D3D device could not be created (D3DERR_NOTAVAILABLE etc. when many instances start at once,
    seen at 8 parallel launches): the game quits at once. A machine problem, not a result (rt4)."""
    if r.get("outcome") != "EXIT":
        return False
    try:
        return "SHOTS CreateDevice -> 8876" in Path(r["paths"]["log"]).read_text(errors="replace")
    except (OSError, KeyError):
        return False


def launch(syms, text, timeout, tag="run", **kw):
    """_launch1 with up to 3 retries of runs whose D3D device creation failed (those are never cached)."""
    for attempt in range(4):
        r = _launch1(syms, text, timeout, tag, **kw)
        if not device_failed(r):
            return r
        try:
            (CACHE_DIR / f"{r['key']}.json").unlink()
        except (OSError, KeyError):
            pass
        print(f"rt: D3D device creation failed in {tag} launch (machine busy); retry {attempt + 1}", flush=True)
        kw["use_cache"] = False
    r["verdict"] = "error"
    r["outcome"] = "DEVICE-FAILED"
    return r

def describe(syms, r, top=8, out=None):
    """Compact human/machine-readable summary lines."""
    L = []
    base = r.get("dllbase", 0x10000000)
    if r.get("exe") == "ours":  # standalone build: addresses are our exe's
        syms = _ours()["syms"]
        L.append("exe: OURS (standalone build, lr2tap.dll)")
    ok, msg = disc_state()
    if not ok:
        L.append(msg)
    L.append(f"outcome {r['outcome']} verdict {r['verdict'].upper()} exit {r.get('exitcode', 0):#x} "
             f"after {r.get('elapsed_ms', 0) / 1000:.1f}s stage {r.get('stage', '?')}{' (cached)' if r.get('cached') else ''}")
    vis = [w for w in r["windows"] if " visible " in w]
    L.append(f"windows {len(r['windows'])} ({len(vis)} visible): " + "; ".join(vis[:3]))
    hits = r["hits"]
    nh = r.get("hooks", 0)
    L.append(f"hooks enabled {nh}, hit {len(hits)} ({sum(hits.values())} calls via original addresses)")
    if hits and top:
        tops = sorted(hits.items(), key=lambda kv: -kv[1])[:top]
        L.append("top hits: " + ", ".join(f"{syms.fn[a][5] if a in syms.fn else hex(a)}={n}" for a, n in tops))
    fatal = [e for e in r["exc"] if e["unhandled"]] or (r["exc"][-1:] if r["verdict"] != "pass" else [])
    L.append(f"exceptions recorded {r.get('exceptions', 0)} (first-chance, incl. handled), "
             f"msgboxes {r.get('msgboxes', 0)}, debug messages {r.get('messages', 0)}")
    if r.get("msgbox"):
        L.append(f"last msgbox {r['msgbox']}")
    for m in r["msgs"][-3:]:
        L.append(f"dbg {m}")
    if r.get("paths", {}).get("shots"):
        sh = r["paths"]["shots"]
        L.append(f"screenshots {len(sh)}: {sh[0]}" + (f" ... {Path(sh[-1]).name}" if len(sh) > 1 else ""))
    if r.get("samples"):
        def fn_of(a):
            if not (0x401000 <= a < 0x548000 or base <= a < base + 0x2000000):
                return "system dll"
            o = syms.owner(a, base)
            return o.rsplit(" +", 1)[0]
        late = [e for t, e in r["samples"] if t >= r["samples"][-1][0] - 5000]
        cnt = {}
        for e in late:
            f = fn_of(e)
            cnt[f] = cnt.get(f, 0) + 1
        L.append(f"main thread, last 5 s ({len(late)} samples): " + "; ".join(
            f"{n * 100 // len(late)}% {f}" for f, n in sorted(cnt.items(), key=lambda kv: -kv[1])[:3]))
        if r["laststack"] and fatal == []:
            chain = [a for a in r["laststack"][1:] if (0x401000 <= a < 0x548000 or base <= a < base + 0x2000000)
                     and syms.is_return(a, base)]
            L.append("  now in " + fn_of(r["laststack"][0]) + "; called from: " + " <- ".join(
                fn_of(a).split(" (")[0] for a in chain[:8]))
    def crash_lines(e, what):
        L.append(f"{what} code {e['code']:#010x} eip {e['eip']:#010x} = {syms.owner(e['eip'], base)}")
        if e["code"] == 0xC0000005:
            L.append(f"  access violation {['reading', 'writing'][e['info0'] & 1] if e['info0'] in (0, 1) else 'dep'} "
                     f"{e['info1']:#010x}")
        L.append("  " + " ".join(f"{k}={e.get(k, 0):08x}" for k in ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp")))
        rets = [a for a in e["stack"] if syms.is_return(a, base)]
        for a in rets[:10]:
            L.append(f"  ret {a:#010x} {syms.owner(a, base)}")
    for e in [e for e in fatal if not e.get("at_close")][:1]:
        crash_lines(e, "CRASH")
    c = r.get("close")
    if c:
        L.append(f"exit (WM_CLOSE at the timeout): {c['state']} exit code {c['code']:#x} after {c['ms']} ms")
        late = [e for e in r["exc"] if e.get("at_close") and e["unhandled"]] or \
               ([e for e in r["exc"] if e.get("at_close")][-1:] if c["state"] == "EXIT-CRASH" else [])
        for e in late[:1]:
            crash_lines(e, "EXIT-CRASH")
    for k, v in r.get("paths", {}).items():
        L.append(f"{k}: {v}")
    if out:
        Path(out).write_text("\n".join(L) + "\n")
    return L


# ---------------------------------------------------------------- commands
def cmd_build(a):
    src = source_hash()  # (perfA) the harness sources this build compiles (shared reference cache key)
    try:
        HARNESS_STAMP.unlink()
    except OSError:
        pass
    p = subprocess.run(["bash", str(ROOT / "tools" / "hook_build.sh")], capture_output=True, text=True, timeout=3600)
    if p.returncode == 0 and source_hash() == src:  # sources edited during the build: no stamp (no shared refs)
        try:
            write_harness_stamp(src)
        except OSError:
            pass
    RTDIR.mkdir(parents=True, exist_ok=True)
    (RTDIR / "build.out.txt").write_text(p.stdout + p.stderr)
    keep = [l for l in p.stdout.splitlines() if l.startswith(("functions:", "self-check", "BUILD", "lr2hook table", "annotated",
                                                               "references", "source gaps", "timing:"))]
    print("\n".join(keep[:16]))
    print(f"details: {RTDIR / 'build.out.txt'}, {BDIR / 'hook_report.txt'}")
    if p.returncode != 0:
        print("rt: BUILD/SELF-CHECK FAILED")
        return 2
    print("rt: build OK")
    return 0


def cmd_run(a):
    syms = Syms()
    allow = sum((x.split(",") for x in a.allow), [])
    deny = sum((x.split(",") for x in a.deny), [])
    text = list_text("allow" if a.all else "deny", allow, deny, a.known_bad, except_items=allow)
    shots = None
    if a.shots and a.shots.startswith("every:"):
        a.shot_every, a.shots = float(a.shots[6:]), None
    if a.shots or a.shot_every or a.trace_at or a.trace_frames:
        shots = {"times": ([float(x) for x in a.shots.split(",")] + [a.timeout - 1]) if a.shots else [],
                 "every": a.shot_every, "burst": a.burst,
                 "trace_at": [float(x) for x in a.trace_at.split(",")] if a.trace_at else [],
                 "trace_frames": [int(x) for x in a.trace_frames.split(",")] if a.trace_frames else [],
                 "trace_n": a.trace_n}
    r = launch(syms, text, a.timeout, tag="run", shot=a.shot, nodll=a.nodll, use_cache=not a.fresh, shots=shots,
               exe=a.exe)
    L = describe(syms, r, out=RTDIR / "run.summary.txt")
    print("\n".join(L[:30]))
    for f in r.get("shots", []) + r.get("traces", []):
        print(f"capture: {f}")
    if a.units:
        per = {}
        for o, n in r["hits"].items():
            e = syms.fn.get(o)
            u = e[4] if e else "?"
            c = per.setdefault(u, [0, 0])
            c[0] += 1
            c[1] += n
        units = syms.units()
        rows = sorted(per.items(), key=lambda kv: -kv[1][0])
        out = RTDIR / "run.units.txt"
        out.write_text("".join(f"{u} {c[0]}/{len(units.get(u, []))} functions hit, {c[1]} calls\n" for u, c in rows))
        print(f"units hit: {len(per)} of {len(units)} hooked units; top: " + ", ".join(
            f"{u} {c[0]}/{len(units.get(u, []))}" for u, c in rows[:12]) + f" (all: {out})")
    return {"pass": 0, "fail": 1}.get(r["verdict"], 2)


def resolve_set(syms, spec):
    units = syms.units()
    if spec in ("all", None):
        return sorted(units)
    if spec == "known-good":
        bad = {x for x, _ in read_known_bad()}
        return sorted(u for u in units if u not in bad)
    out = []
    for u in map(unit_key, spec.split(",")):
        if u not in units:
            die(f"unknown or unhookable unit {u}")
        out.append(u)
    return out


class Bisector:
    """Finds culprits with parallel launches: each round tests up to RT_SLOTS candidate sets at once
    (k-ary search). Results are cached per configuration, so an interrupted bisect resumes for free."""

    def __init__(self, syms, timeout, max_launches, known_bad, repeat=1):
        self.syms, self.timeout, self.max, self.known_bad = syms, timeout, max_launches, known_bad
        self.repeat = max(1, repeat)
        self.launches = 0
        self.log = []
        self.last = None
        self.oracle = None  # rt4: r -> True if the run counts as failing (state oracle, bisect --state)

    def _texts(self, items, base_items):
        allow = list(base_items) + list(items)
        text = list_text("deny", allow, (), self.known_bad, except_items=allow)
        # repeats are separate cache entries (the DLL ignores `#` lines)
        return [text if k == 0 else text + f"# repeat {k}\n" for k in range(self.repeat)]

    def test_many(self, configs):
        """configs: [(items, base_items)] -> [True if that configuration FAILS] (any repeat failing)."""
        jobs = []
        for ci, (items, base) in enumerate(configs):
            for t in self._texts(items, base):
                jobs.append((ci, t))
        new = sum(1 for _, t in jobs if not cache_get(cache_key(self.syms, t, self.timeout)))
        if self.launches + new > self.max:
            raise StopIteration
        self.launches += new
        fails = [False] * len(configs)
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, SLOTS)) as ex:
            futs = {ex.submit(launch, self.syms, t, self.timeout, "bisect"): (ci, t) for ci, t in jobs}
            for f in concurrent.futures.as_completed(futs):
                r = f.result()
                if r["verdict"] == "error":
                    die("harness error during bisect: " + r["outcome"])
                # (rt5) an oracle may answer None = inconclusive (e.g. the trace ends before the frame that
                # decides, because the machine was busy): relaunch that configuration fresh, twice at most. With a
                # state oracle a NOT-REACHED run (race not reached in time) goes to the oracle too.
                def judged(r):
                    return self.oracle and (r["verdict"] == "pass" or "NOT-REACHED" in r["outcome"])
                verdict = self.oracle(r) if judged(r) else None
                for _retry in range(2):
                    if not (judged(r) and verdict is None):
                        break
                    print("  inconclusive run, relaunching it", flush=True)
                    r = launch(self.syms, futs[f][1], self.timeout, "bisect",
                               use_cache=False)
                    verdict = self.oracle(r) if judged(r) else None
                if judged(r) and verdict is None:
                    die("bisect: a configuration stays inconclusive after 2 relaunches (machine too busy?)")
                if (r["verdict"] == "fail" and not judged(r)) or (judged(r) and verdict):
                    fails[futs[f][0]] = True
                    self.last = r
                elif self.last is None:
                    self.last = r
        for (items, base), fl in zip(configs, fails):
            self.log.append(f"{'FAIL' if fl else 'pass'} {len(items)}+{len(base)} items")
        return fails

    def test(self, items, base_items=()):
        return self.test_many([(items, base_items)])[0]

    def minimal(self, items, base=()):
        """Culprits among items, given that base+items fails and base alone passes: search the shortest
        failing prefix (k cut points per round); its last item is a culprit. If base+culprits still passes,
        the failure needs a partner from the rest of that prefix: repeat on it. Assumes enabling more
        items never cures a failure. Returns the culprits (each necessary given the others)."""
        found = []
        cur = list(items)
        base = list(base)
        k = max(1, SLOTS)
        while cur:
            if found and self.test([], base + found):
                return found
            lo, hi = 0, len(cur)  # base+found+cur[:hi] fails, base+found+cur[:lo] passes
            while hi - lo > 1:
                cuts = sorted({lo + (hi - lo) * (j + 1) // (k + 1) for j in range(k)} - {lo, hi})
                if not cuts:
                    cuts = [(lo + hi) // 2]
                res = self.test_many([(cur[:c], base + found) for c in cuts])
                new_lo, new_hi = lo, hi
                for c, fl in zip(cuts, res):
                    if fl:
                        new_hi = min(new_hi, c)
                for c, fl in zip(cuts, res):
                    if not fl and c < new_hi:
                        new_lo = max(new_lo, c)
                lo, hi = new_lo, new_hi
            found.append(cur[hi - 1])
            cur = cur[:hi - 1]
        return found


def cmd_bisect(a):
    syms = Syms()
    if a.reset:
        shutil.rmtree(CACHE_DIR, ignore_errors=True)
    if getattr(a, "scenario", None) and not getattr(a, "state", None):
        # (tools16) a crash/probe bisect of a scenario: its keys, args, env (save fixture, actions), clock and probe
        t = scenario_env(a.scenario)
        if a.timeout == DEFAULT_TIMEOUT:
            a.timeout = t
    items = resolve_set(syms, a.frm)
    b = Bisector(syms, a.timeout, a.max, True, a.repeat)
    if getattr(a, "state", None):
        b.oracle = state_oracle(syms, a, b)
    state = RTDIR / "bisect.state.txt"
    try:
        full, none = b.test_many([(items, []), ([], [])])
        if none:
            print("rt: the baseline with zero hooks already fails: harness problem, not a source bug")
            return 2
        if not full:
            print(f"rt: the full set ({len(items)} units) passes; nothing to bisect")
            return 0
        units = b.minimal(items)
        print(f"culprit units: {', '.join(units)}")
        fns = []
        for u in units:
            others = [x for x in units if x != u]
            fn = [f"{o:#x}" for o in syms.units()[u]]
            if len(fn) > 1:
                fns += b.minimal(fn, others + fns)
            else:
                fns += fn
        culprits = fns
    except StopIteration:
        state.write_text("\n".join(b.log) + "\n")
        print(f"rt: launch budget ({a.max}) used up; rerun the same command to continue (results are cached)")
        print(f"log: {state}")
        return 2
    print(f"culprit functions ({len(culprits)}): " + ", ".join(
        f"{c} {syms.fn[int(c, 16)][5]} ({syms.fn[int(c, 16)][4]})" for c in culprits))
    b.last = None
    try:
        b.max += 1  # (rt5) the reproduce launch must not die on a used-up budget once the culprits are known
        b.test([], culprits)  # reproduce with only the culprits
    except StopIteration:
        pass
    if b.last is not None:
        L = describe(syms, b.last, top=0, out=RTDIR / "bisect.summary.txt")
        print("\n".join(L[:20]))
    print(f"launches {b.launches} (+ cached), {SLOTS} in parallel; log: {state}")
    state.write_text("\n".join(b.log) + "\nculprits " + " ".join(culprits) + "\n")
    return 1


def cmd_unit(a):
    syms = Syms()
    units = syms.units()
    u = unit_key(a.unit)
    if u not in units:
        allu = syms.units(hookable_only=False)
        die(f"{u}: no hookable functions ({'none hookable' if u in allu else 'unknown unit'}); see hook_report.txt", 2)
    if a.isolated:
        text = list_text("deny", [u])
    else:
        text = list_text("allow", [u], (), True, except_items=[u])
    r = launch(syms, text, a.timeout, tag="unit")
    mine = {o for o in units[u]}
    hit = {o: n for o, n in r["hits"].items() if o in mine}
    if r["verdict"] == "pass":
        word = "PASS" if hit else "NOT-HIT"
    elif r["verdict"] == "fail":
        word = "FAIL"
    else:
        word = "ERROR"
    if word == "FAIL" and not a.isolated:
        base = launch(syms, list_text("allow", (), [u], True), a.timeout, tag="baseline")
        if base["verdict"] != "pass":
            print(f"rt: {u}: the known-good baseline itself fails ({base['outcome']}); "
                  "result says nothing about this unit (harness/baseline problem)")
            word = "BASELINE-FAILS"
    print(f"{word} {u}: {len(hit)}/{len(mine)} hookable functions hit"
          + (": " + ", ".join(f"{syms.fn[o][5]}={n}" for o, n in sorted(hit.items(), key=lambda kv: -kv[1])[:6])
             if hit else ""))
    L = describe(syms, r, top=0, out=RTDIR / "unit.summary.txt")
    print("\n".join(L[:24]))
    return {"PASS": 0, "NOT-HIT": 0, "FAIL": 1}.get(word, 2)


def window_ms(r):
    for w in r["windows"]:
        if " Saracen II visible " in w:
            m = re.search(r"at_ms (\d+)", w)
            return int(m.group(1)) if m else None
    return None


def cmd_ramp(a):
    """Concurrency ceiling: N simultaneous launches per level; time to the game window, verdicts, hits."""
    global SLOTS
    syms = Syms()
    text = list_text("allow" if a.all else "deny", (), (), a.all)
    rows = []
    for n in [int(x) for x in a.levels.split(",")]:
        SLOTS = n
        with concurrent.futures.ThreadPoolExecutor(max_workers=n) as ex:
            rs = list(ex.map(lambda i: launch(syms, text + f"# ramp {n}.{i}\n", a.timeout, f"ramp{n}",
                                              use_cache=False, nodll=a.nodll), range(n)))
        wins = [window_ms(r) for r in rs]
        ok = sum(1 for r in rs if r["verdict"] == "pass")
        got = [w for w in wins if w is not None]
        med = sorted(got)[len(got) // 2] if got else None
        hits = sorted(len(r["hits"]) for r in rs)
        calls = sorted(sum(r["hits"].values()) for r in rs)
        rows.append((n, ok, med, max(got) if got else None, hits[len(hits) // 2], calls[len(calls) // 2]))
        print(f"level {n}: pass {ok}/{n}, window at median {med} ms max {max(got) if got else None} ms, "
              f"functions hit median {hits[len(hits) // 2]}, calls median {calls[len(calls) // 2]}", flush=True)
    out = RTDIR / "ramp.txt"
    out.write_text("level pass window_median_ms window_max_ms hit_median calls_median\n"
                   + "\n".join(" ".join(str(x) for x in r) for r in rows) + "\n")
    print(f"table: {out}")
    return 0


def cmd_show(a):
    syms = Syms()
    d = Path(a.run)
    if not d.is_absolute() and not d.exists():
        d = RUNS / a.run
    r = parse_result(d / "result.txt")
    r["verdict"] = verdict(r)
    r["paths"] = {"dir": str(d)}
    print("\n".join(describe(syms, r, top=a.top)))
    if a.unit:
        want = {unit_key(u) for u in a.unit.split(",")}
        rows = sorted(((n, o) for o, n in r["hits"].items() if o in syms.fn and syms.fn[o][4] in want), reverse=True)
        for n, o in rows:
            print(f"  hit {n:>10} {o:#x} {syms.fn[o][5]} ({syms.fn[o][4]})")
    return 0


# Canned scenarios: game command line, scripted keys, timeout. Coverage (functions / units of ours that ran)
# is the metric. Keys: ESC skips the 2nd and 3rd intro movie (FUN_00499500 polls GetAsyncKeyState(VK_ESCAPE)
# every 100 ms; the first movie, "LEGO splash", is not skippable), so ESC is pressed every 1.5 s through the
# movie phase.
def _every(key, start, end, step):
    out, t = [], start
    while t <= end:
        out.append(f"{t:g}:{key}")
        t += step
    return ",".join(out)


_SKIP_MOVIES = _every("ESC/A", 3, 40, 1.5)  # /A: GetAsyncKeyState only, so the menus never see it
# Front end -> arcade race (zero-hook walk checked with screenshots, fast start; the main menu is up at ~10 s):
# 1 PLAYER, DOWN to ARCADE, world SANDY BAY, track DIG-A-BRICK, LAPS 2, ENTER NAME (the tick is preselected),
# CHOOSE RACER, car, -> loading -> race (racing at ~50 s). /D = DirectInput only.
# Times are ACTIVE time (LR2HOOK_KEYCLOCK=active: frames, <= 50 ms each; ~ wall time - 7 s here), so slower
# loading (all hooks, 8 parallel instances in a bisect) stretches the script instead of breaking it. Two spare
# ENTERs (34, 37) cover a late "ARE YOU HAPPY WITH YOUR CHOICES"; they are harmless in the race.
_TO_RACE = ("6:ENTER/D,8:DOWN/D,10:ENTER/D,13:ENTER/D,16:ENTER/D,19:ENTER/D,22:ENTER/D,25:ENTER/D,28:ENTER/D,"
            "31:ENTER/D,34:ENTER/D,37:ENTER/D")
# (rt10) Adventure > CONTINUE GAME > YES (the confirmation defaults to NO): the saved game's world, mode 3 at ~25 s.
_ADV_CONTINUE = "6:ENTER/D,9:ENTER/D,12:DOWN/D,14:ENTER/D,17:LEFT/D,19:ENTER/D"


def _yes_pairs(start, end, step, double=False):
    """LEFT then ENTER one second later, every step s: advances dialogs and answers a YES/NO question YES.
    double (tools16): a second LEFT 0.6 s later and ENTER at 1.1 s, for a YES/NO box that opens between the first LEFT
    and the ENTER (the Dino jump question, at 5.75 s of its script, was answered NO that way)."""
    out, t = [], start
    while t <= end:
        out.append(f"{t:g}:LEFT/D,{t + 0.6:g}:LEFT/D,{t + 1.1:g}:ENTER/D" if double else f"{t:g}:LEFT/D,{t + 1:g}:ENTER/D")
        t += step
    return ",".join(out)


# In a race: g_unk0x554450 (game mode) = 4 and the race manager's state [[0x554474]+0x58] = 2 (arcade, racing).
_RACE_PROBE = ("0x554450;0x554474>0x58", ["0x554450=4", "0x554474>0x58=2"])
# name: (game command line, scripted keys, timeout s, what "reached" means, fast start)
SCENARIOS = {
    "boot": ("/windowed", "", 25, "start-up and the intro movies, no input", False),
    "intro": ("/windowed", _SKIP_MOVIES, 55, "intro movies skipped with ESC, front end", False),
    "menu": ("/windowed", "", 20, "front end main menu (fast start)", True),
    "race": ("/windowed", _TO_RACE + ",42:UP/D:20000", 70, "arcade race Sandy Bay, accelerating 20 s", True),
    # (rt6) zero-hook walks checked with screenshots (fast start, --fixed-step 33333, key clock active):
    # pause: the race, ESC at 50 s opens PAUSED (RESUME / RESTART / MUSIC VOL / SFX VOL / QUIT RACE), DOWN DOWN to
    # MUSIC VOL, LEFT / RIGHT (volume back where it was), ESC resumes.
    "pause": ("/windowed", _TO_RACE + ",42:UP/D:20000,50:ESC/D,53:DOWN/D,55:DOWN/D,57:LEFT/D,59:RIGHT/D,61:ESC/D",
              80, "arcade race with the pause menu", True),
    # builder: MAIN MENU 1 PLAYER -> ADVENTURE -> NEW GAME -> the character builder (up at ~40 s), browse faces.
    "builder": ("/windowed", "6:ENTER/D,9:ENTER/D,13:ENTER/D,17:ENTER/D,44:RIGHT/D,46:RIGHT/D,48:LEFT/D,50:ENTER/D,"
                "53:RIGHT/D,55:ENTER/D", 65, "adventure new game, character builder", True),
    # options: GAME OPTIONS -> SOUND, ESC, CONTROLS, ESC, CATCH UP, ESC (GRAPHICS is skipped: nothing is changed or
    # written).
    "options": ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,15:ESC/D,17:DOWN/D,18:ENTER/D,21:ESC/D,"
                "23:DOWN/D,24:DOWN/D,25:ENTER/D,28:ESC/D,30:ESC/D", 40, "game options screens", True),
    # twoplayer: MAIN MENU 2 PLAYER, ENTER through both players' choices -> split-screen race (~52 s), both idle
    # then player 1 accelerating.
    "twoplayer": ("/windowed", "6:DOWN/D,7:ENTER/D," + ",".join(f"{t}:ENTER/D" for t in range(10, 65, 3))
                  + ",70:UP/D:20000", 100, "2-player split-screen arcade race", True),
    # demo: no input; after 45 s idle on the main menu the attract mode starts AI-only demo races that cycle the
    # worlds (Mars at ~90 s, Arctic at ~210 s of game time); race state 3 = demo racing. (rt9) Timeout 200 s: the
    # second demo race runs ~172-232 s; at 240 s even the zero-hook original was between races (NOT-REACHED).
    "demo": ("/windowed", "", 200, "attract-mode demo races (AI only, other worlds)", True),
    # (rt7) fullrace: the race scenario's menu path, then lr2hook's autosteer (LR2HOOK_AUTOSTEER, hook/hookmain.cpp)
    # drives the player round Sandy Bay along an AI racer's lap (tools/steer/sandybay.txt) to the finish and the
    # results screen. The decision is a function of the presented state, so fixed-step runs stay deterministic.
    "fullrace": ("/windowed", _TO_RACE, 260, "arcade race Sandy Bay driven to the finish (autosteer)", True),
    # (rt9) adventure: 1P > ADVENTURE > NEW GAME, ENTER through the character builder (~40 s) and the car builder's
    # tutorial (~66 s), three ESCs up to the car builder's top bar, RIGHT to the garage, ENTER through Sparky's
    # introduction in the Sandy Bay adventure world (game mode 3 = foyer / explore, ~150 s), then drive 30 s
    # (UP, a LEFT and a RIGHT tap; the car ends in the sea and respawns). Zero-hook walk checked with screenshots.
    "adventure": ("/windowed", "6:ENTER/D,9:ENTER/D,13:ENTER/D,17:ENTER/D," + _every("ENTER/D", 44, 120, 4)
                  + ",124:ESC/D,128:ESC/D,132:ESC/D,136:RIGHT/D," + _every("ENTER/D", 140, 196, 4)
                  + ",200:UP/D:30000,210:LEFT/D:600,220:RIGHT/D:600", 248,
                  "adventure new game: character + car builder, then driving in the Sandy Bay world", True),
    # (rt10) Save-game adventure scenarios: 1P > ADVENTURE > CONTINUE GAME > YES loads the save fixture LR2_SAVES
    # (a local-only copy of a player's save that has the other worlds open; see SAVES_DIR) into the Sandy Bay world
    # (mode 3) at ~25 s. lr2hook's scripted teleports (LR2HOOK_ACTIONS, tools/steer/*_act.txt) then put the car into
    # a trigger sphere instead of driving there. bossmars / bossarctic: the jump point to Mars / the Arctic, the talk
    # button (key 3, DIK 0x04), LEFT + ENTER pairs answer YES through Sparky's dialog, the world loads (~80 s), a
    # second teleport into the foyer's boss gate starts the boss challenge race (mode 4, game kind 6, track 5; the
    # mech / the berg), the player holds UP. bonus: into the lower Sandy Bay bonus vortex -> the bonus game (mode 6),
    # LEFT + ENTER through its introduction, then UP. Zero-hook walks checked with screenshots (rt10).
    "bossmars": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3) + "," + _yes_pairs(93, 99, 3)
                 + ",102:UP/D:50000", 170, "adventure save: jump to Mars, the Mars boss challenge race (mech)", True),
    "bossarctic": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3) + "," + _yes_pairs(93, 99, 3)
                   + ",102:UP/D:50000", 170, "adventure save: jump to the Arctic, the Arctic boss challenge race (berg)",
                   True),
    "bonus": ("/windowed", _ADV_CONTINUE + "," + _yes_pairs(34, 100, 3) + ",104:UP/D:30000", 150,
              "adventure save: the Sandy Bay bonus game (through the bonus vortex)", True),
    # (tools16) the other two bosses, same route as bossmars (teleports: tools/steer/boss{dino,cc}_act.txt; gate
    # positions and indices from DINO.WRL / CARCRAZE.WRL: build/scratch-tools16/hs.py).
    "bossdino": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3, True) + "," + _yes_pairs(93, 99, 3)
                 + ",102:UP/D:50000", 170, "adventure save: jump to Dino Island, its boss challenge race (Sanister)",
                 True),
    "bosscc": ("/windowed", _ADV_CONTINUE + ",34:0x04/D,45.5:0x04/D,48.5:0x04/D," + _yes_pairs(38, 71, 3, True) + "," + _yes_pairs(93, 99, 3)
               + ",102:UP/D:50000", 170, "adventure save: jump to Xalax, its boss challenge race (Rocket Racer)", True),
    # (cov1) coverage scenarios for the equivalent-not-identical tail. weapons: the Sandy Bay
    # race with the player holding UP and tapping every candidate fire / weapon key (SPACE, CTRL, ALT, SHIFT, digits 1,2,4)
    # every 1.5 s from 52 s, so the player's picked-up weapons and the AI's fire (nemesis, shockwave, ice spikes ...).
    "weapons": ("/windowed", _TO_RACE + ",42:UP/D:40000," + _every("SPACE/D", 52, 100, 1.5) + "," + _every("CTRL/D", 52.5, 100, 1.5)
                + "," + _every("0x02/D", 53, 100, 1.5) + "," + _every("0x03/D", 53.5, 100, 1.5) + "," + _every("ALT/D", 54, 100, 3),
                110, "arcade race Sandy Bay, fire keys tapped throughout", True),
    # fullfire: the fullrace lap (autosteer round Sandy Bay, picks up the powerup bricks on the way) with the default keyboard
    # player 1 buttons 1..6 (DIK 0x02..0x07; gamemgr.cpp SetDefaultControllerMappings) tapped in turn every 0.4 s from 52 s:
    # one of them fires the held weapon.
    "fullfire": ("/windowed", _TO_RACE + "," + ",".join(_every(f"0x0{d}/D", 52 + 0.4 * (d - 2), 235, 2.4) for d in range(2, 8)),
                 260, "arcade race Sandy Bay driven to the finish, weapon buttons tapped throughout", True),
    # options2: SOUND with LEFT/RIGHT on the sliders, CONTROLS with ENTER (rebind prompt) then ESC.
    "options2": ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,13.5:DOWN/D,14.5:LEFT/D,15.2:LEFT/D,16:RIGHT/D,16.7:RIGHT/D,"
                 "17.5:DOWN/D,18.5:LEFT/D,19.2:RIGHT/D,20.5:ESC/D,22:ESC/D,24:DOWN/D,25:ENTER/D,27:DOWN/D,28:ENTER/D,30:ESC/D,32:RIGHT/D,"
                 "33:ENTER/D,35:ESC/D,37:ESC/D,39:ESC/D", 50, "game options: sound sliders, controls rebind attempt", True),
}
# highsound: GAME OPTIONS -> SOUND -> QUALITY, one right from the default (MEDIUM, stereo) to "high" (DirectSound3D: the game's
# other driver, cSound3D), back out to the main menu with its move sounds, then the race scenario's path, 26 s later.
SCENARIOS["highsound"] = ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,14:DOWN/D,15:DOWN/D,16:ENTER/D,"
                          "19:RIGHT/D,20:ENTER/D,22:ESC/D,24:ESC/D,28:UP/D,29:UP/D,30:UP/D,"
                          + ",".join(f"{float(t.split(':')[0]) + 26:g}:{t.split(':', 1)[1]}" for t in _TO_RACE.split(","))
                          + ",68:UP/D:20000", 100, "sound quality set to high (DirectSound3D), then an arcade race", True)
# (cov2) cheats: the front-end main menu's cLegoCheatDetector (cSecondaryManager::UpdateMenu) sees the stick-edge codes
# g_cheatSequence11 (LEFT x4, RIGHT x4, UP x4, DOWN x4; stick dir 0..3 = AxesBits 1, 2, 4, 8 = left, right, up, down) and
# g_cheatSequence12 (L R U D L R, each x3); taps 0.16 s apart, held 70 ms (the default hold is 250 ms, which merges taps into one edge) (repeat limit 0.3 s on the game clock). With the save fixture loaded the cheat
# reaches cStoryManager::ActivateCheat when gpRaceData->m_unk0x04 is set.
def _cheat_taps(start, groups):
    out, t = [], start
    for key, n in groups:
        for _ in range(n):
            out.append(f"{t:g}:{key}/D:70")
            t += 0.16
    return ",".join(out)


SCENARIOS["cheats"] = ("/windowed", _cheat_taps(8, [("LEFT", 4), ("RIGHT", 4), ("UP", 4), ("DOWN", 4)]) + ","
                       + _cheat_taps(14, [(k, 3) for k in ("LEFT", "RIGHT", "UP", "DOWN", "LEFT", "RIGHT")]), 30,
                       "front-end main menu: stick cheat codes 11 and 12 typed with the arrow keys", True)
# advcheats: the same codes in the Sandy Bay adventure world (save fixture, ~25 s in): ESC opens the pause menu (UpdateMenu), then
# the codes, where gpRaceData->m_unk0x04 should be set, so cLegoCheatDetector::ActivateCheat reaches cStoryManager::ActivateCheat.
SCENARIOS["advcheats"] = ("/windowed", _ADV_CONTINUE + ",40:ESC/D," + _cheat_taps(44, [("LEFT", 4), ("RIGHT", 4), ("UP", 4), ("DOWN", 4)]) + "," + _cheat_taps(52, [(k, 3) for k in ("LEFT", "RIGHT", "UP", "DOWN", "LEFT", "RIGHT")]), 70,
                          "adventure save: pause menu, stick cheat codes 11 and 12", True)
# giveweapons: the fullrace lap (autosteer), and lr2hook's "weapon MS TYPE" actions (tools/steer/giveweapons_act.txt) hand the
# player's racer weapon types 1..7 in turn (cWeaponsManager::RacerDemandsAWeapon); buttons 1..6 and SPACE are tapped every 6 s
# so the held weapon is fired (the AI racers rarely get shockwave / ice spikes etc.). Needs no save fixture.
SCENARIOS["giveweapons"] = ("/windowed", _TO_RACE + "," + ",".join(_every(f"0x0{d}/D", 52 + 1.0 * (d - 2), 150, 7) for d in range(2, 8)),
                            200, "arcade race Sandy Bay, player given weapon types 1..7 in turn and firing", True)
# demoweapons: the attract-mode demo (AI only), lr2hook's "weapon MS TYPE" actions (tools/steer/demoweapons_act.txt) give its first
# racer weapon types 1..7 in turn (key clock: there is no key script, so it may not run); the AI fires them itself (carai.cpp StandardProjectileUsage). (A human player's fire
# key does not fire a given weapon in giveweapons:.)
SCENARIOS["demoweapons"] = ("/windowed", "1:ESC/A", 200, "attract-mode demo race, its first racer given shockwave then ice spikes", True)
# fullrace_end: fullrace, then ENTER taps (hold 100 ms) every 4 s from 150 s: past the finish the results screen (race state 6) waits
# for a human's button press, after which cRaceManager::AdjustDynamicDifficulty runs (if m_unk0x60 == 0) and the next states follow.
SCENARIOS["fullrace_end"] = ("/windowed", SCENARIOS["fullrace"][1] + "," + _every("ENTER/D:100", 150, 255, 4), 270,
                             "arcade race Sandy Bay driven to the finish, ENTER taps through the results screens", True)
# graphics: GAME OPTIONS -> GRAPHICS (3rd entry: the screen that builds the cSlider rows, cSlider::FUN_0041a340): LEFT then RIGHT on
# the first slider (net zero change; the display-mode slider, which would call cDisplay::SetMode, is not touched), ESC out.
SCENARIOS["graphics"] = ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:DOWN/D,13:DOWN/D,15:ENTER/D,18:LEFT/D:70,"
                         "19.5:RIGHT/D:70,21:ESC/D,23:ESC/D,25:ESC/D", 40, "game options: graphics screen, first slider left/right", True)
# resolution: GAME OPTIONS -> GRAPHICS -> 4th slider two steps up, confirm (the device is reset), back to the main menu. Full
# screen, on a desktop of its own. In a window (resolutionw) the original does nothing and the port resizes it, so from the
# confirmation on the two differ.
_RESOLUTION = ("6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:DOWN/D,13:DOWN/D,15:ENTER/D,17:DOWN/D,18:DOWN/D,19:DOWN/D,"
               "20.5:RIGHT/D:70,21.5:RIGHT/D:70,22.5:DOWN/D,23.5:ENTER/D,28:ESC/D,30:ESC/D")
SCENARIOS["resolution"] = ("", _RESOLUTION, 40, "full screen: change the screen resolution", True)
SCENARIOS["resolutionw"] = ("/windowed", _RESOLUTION, 40, "the same in a window: ours resizes it, the original does nothing", True)
# (cov1) arcade races in the other worlds. Needs the save fixture (LR2_SAVES=continue1) so the worlds are open: the CHOOSE WORLD
# list is SANDY BAY (selected), DINO ISLAND, MARS, ARCTIC, XALAX; n DOWNs then ENTER at ~13 s, then the _TO_RACE path.
def _world_race(n, fire=True, track=0):
    keys = "6:ENTER/D,8:DOWN/D,10:ENTER/D," + ",".join(f"{12 + 0.4 * i:g}:DOWN/D" for i in range(n))
    keys += ",13.8:ENTER/D," + ",".join(f"{15 + 0.4 * i:g}:DOWN/D" for i in range(track)) + ",16.5:ENTER/D,19:ENTER/D,22:ENTER/D,25:ENTER/D,28:ENTER/D,31:ENTER/D,34:ENTER/D,37:ENTER/D,42:UP/D:40000"
    if fire:
        keys += "," + _every("SPACE/D", 52, 100, 2) + "," + _every("CTRL/D", 53, 100, 2)
    return keys


for _n, _w in ((1, "dino"), (2, "mars"), (3, "arctic"), (4, "xalax")):
    SCENARIOS[f"race_{_w}"] = ("/windowed", _world_race(_n), 110, f"arcade race in {_w} (save fixture, world select DOWN x{_n})", True)
# (perfA) frame budgets of fixed-step runs (frames at 33333 us = 30 per game second), where the scenario's timeout
# (wall seconds, tuned for the real clock) would be too short as game time: the race's statediff window must reach
# well past the race start (frame ~1260) - rt7's culprits diverged at frames 2565 (0x456a00) and 6544 (demo).
FIXED_FRAMES = {"race": 6000}
# Extra lr2hook environment per scenario (rt7).
_SCENARIO_ENV = {
    "fullrace": {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt")},
    # (rt9) the adventure world has no race manager: trace the foyer manager's state and its player car
    "fullfire": {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt")},
    "adventure": {"LR2_TRACE_EXTRA": str(Path(__file__).resolve().parent / "steer" / "adventure_trace.txt")},
    # (rt10) save-game adventure scenarios: the save fixture, the scripted teleports, the extra trace fields
    **{name: {"LR2_SAVES": "continue1",
              "LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / f"{name}_act.txt"),
              "LR2_TRACE_EXTRA": str(Path(__file__).resolve().parent / "steer" / "adventure2_trace.txt"),
              # (tools16) the fixed-step clock: on the wall clock ~half of all-hook runs (and some zero-hook runs) crash
              # at ~21 s in cScriptTrigger::VTable0x18 -> cObject::IsVisible with gpCurrentCamera not yet set while the
              # saved world loads; fixed-step runs never did (20+ runs) and finish the 170 s budget in ~6 s headless
              "LR2HOOK_FIXEDSTEP": "33333"}
       for name in ("bossmars", "bossarctic", "bonus", "bossdino", "bosscc")},
}
_SCENARIO_ENV["giveweapons"] = {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt"),
                                "LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / "giveweapons_act.txt"),
                                "LR2HOOK_FIXEDSTEP": "33333"}  # (cov2)
_SCENARIO_ENV["demoweapons"] = {"LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / "demoweapons_act.txt")}  # (cov2)
_SCENARIO_ENV["fullrace_end"] = dict(_SCENARIO_ENV["fullrace"])  # (cov2)
_SCENARIO_ENV["cheats"] = {"LR2_SAVES": "continue1"}  # (cov2)
_SCENARIO_ENV["advcheats"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# Each boss race left by the pause menu's last entry, back into the world. Xalax's starts later, after its introduction.
for _n, _t in (("bossmars", 135), ("bossarctic", 135), ("bossdino", 135), ("bosscc", 185)):
    _keys = ("ESC", "DOWN", "DOWN", "DOWN", "DOWN", "ENTER", "LEFT", "ENTER")
    SCENARIOS[f"{_n}_quit"] = ("/windowed", SCENARIOS[_n][1].split(",102:")[0] + "".join(
        f",{_t + 2 * _i}:{_k}/D" for _i, _k in enumerate(_keys)), _t + 40, SCENARIOS[_n][3] + ", then quit", True)
    _SCENARIO_ENV[f"{_n}_quit"] = _SCENARIO_ENV[_n]
# Seven times into the adventure's world and back to the main menu: what stays behind in the game's heap adds up. In a browser the fifth
# return crashed (blocks of the WebGPU library between the game's).
def _requit(times):
    keys = []
    for i in range(times):
        t = 6 + 50 * i
        keys += [(t, "ENTER"), (t + 3, "ENTER"), (t + 6, "DOWN"), (t + 8, "ENTER"), (t + 11, "LEFT"), (t + 13, "ENTER"), (t + 30, "ESC"),
                 (t + 32, "UP"), (t + 35, "ENTER"), (t + 37, "LEFT"), (t + 39, "ENTER")]
    return ",".join(f"{t}:{key}/D" for t, key in keys)


SCENARIOS["requit"] = ("/windowed", _requit(7), 356, "continue the adventure and quit to the menu, seven times", True)
_SCENARIO_ENV["requit"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# (cov1) the same with the track list moved down: race_<world>_t<k> = the k-th track below the first (snow, night sky ...)
for _n, _w in ((1, "dino"), (2, "mars"), (3, "arctic"), (4, "xalax")):
    for _k in (1, 2):
        SCENARIOS[f"race_{_w}_t{_k}"] = ("/windowed", _world_race(_n, track=_k), 110,
                                          f"arcade race in {_w}, track {_k} down the list (save fixture)", True)
for _w in [f"{w}{t}" for w in ("dino", "mars", "arctic", "xalax") for t in ("", "_t1", "_t2")]:  # (cov1) fixed-step clock for determinism (as the boss scenarios)
    _SCENARIO_ENV[f"race_{_w}"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# Scenarios whose "reached" is checked by a memory probe at the timeout (mode 4 = race; race state 2 / 3 = demo).
_PROBES = {
    "race": _RACE_PROBE,
    "pause": _RACE_PROBE,
    "highsound": _RACE_PROBE,
    "twoplayer": _RACE_PROBE,
    "demo": ("0x554450;0x554474>0x58", ["0x554450=4"]),
    "adventure": ("0x554450", ["0x554450=3"]),  # game mode 3: foyer / explore (adventure world)
    "fullrace": ("0x554450;0x554474>0x58", ["0x554450=4", "0x554474>0x58=6"]),  # race over: state 2 racing -> 4 finished -> 6 results
    # (rt10) racing (mode 4, race state 2) the boss challenge (game kind 6) of world 3 (Mars) / 1 (Arctic)
    "bossmars": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc",
                 ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=3"]),
    "bossarctic": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc",
                   ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=1"]),
    "bonus": ("0x554450;0x53e3c0>0xc", ["0x554450=6", "0x53e3c0>0xc=0"]),  # game mode 6: bonus game, Sandy Bay
    # (tools16) world 2 = Dino Island, 4 = Xalax (cc); +0x1e04 of the story manager = the track unlock bits (shown)
    "bossdino": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc;0x554484>0x1e04",
                 ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=2"]),
    "bosscc": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc;0x554484>0x1e04",
               ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=4"]),
}


def set_clock(speed=None, fixed_step=None, fast=None):
    """Clock / fast-start options for lr2hook.dll (env vars, part of the result-cache key)."""
    for k, v in (("LR2HOOK_SPEED", speed), ("LR2HOOK_FIXEDSTEP", fixed_step)):
        if v is not None:
            os.environ[k] = str(v)
    if fast is not None:
        if fast:
            os.environ["LR2HOOK_FASTSTART"] = "1"
        else:
            os.environ.pop("LR2HOOK_FASTSTART", None)


# (nd1) Headless mode: lr2hook / lr2tap give the game a null Direct3D 8 (hook/nulld3d8.cpp) whose adapter answers are
# replayed from D3D_CAPTURE, recorded once on the real device with `rt.sh d3dcapture` (display awake). No display is
# needed; state and draw-call traces are those of the real device (validated:); screenshots are
# black (pixel oracle: --real-display). The capture's content is part of every cache key (d3d_key).
D3D_CAPTURE = SHARED / "build-hook" / "d3d8_capture.txt"


def set_headless(flag=None):
    if flag is None:
        flag = os.environ.get("RT_HEADLESS", "0") == "1"
    if not flag:
        os.environ.pop("LR2HOOK_HEADLESS", None)
        os.environ.pop("LR2HOOK_D3DDATA", None)
        return
    if not D3D_CAPTURE.exists():
        print(f"rt: --headless needs {D3D_CAPTURE}: run `tools/rt.sh d3dcapture` once with the display awake "
              "(or use --real-display / RT_HEADLESS=0)", flush=True)
        sys.exit(2)
    os.environ["LR2HOOK_HEADLESS"] = "1"
    os.environ["LR2HOOK_D3DDATA"] = str(D3D_CAPTURE)


def d3d_key():
    if os.environ.get("LR2HOOK_HEADLESS") != "1":
        return ""
    try:
        return " d3d=" + hashlib.sha1(D3D_CAPTURE.read_bytes()).hexdigest()[:12]
    except OSError:
        return " d3d=missing"


def cmd_d3dcapture(a):
    """One zero-hook launch of a scenario on the REAL device with LR2HOOK_D3DCAPTURE: every adapter answer, the
    behaviour probes and the game's GetAvailableTextureMem / ValidateDevice answers -> D3D_CAPTURE."""
    tmp = D3D_CAPTURE.with_suffix(".new")
    D3D_CAPTURE.parent.mkdir(parents=True, exist_ok=True)
    if tmp.exists():
        tmp.unlink()
    env = dict(os.environ, LR2HOOK_D3DCAPTURE=str(tmp), RT_HEADLESS="0")
    env.pop("LR2HOOK_HEADLESS", None)
    p = subprocess.run([sys.executable, str(Path(__file__).resolve()), "scenario", a.scenario, "--zero", "--fresh",
                        "--real-display"], env=env, text=True, capture_output=True, errors="replace")
    print(p.stdout.strip().splitlines()[0] if p.stdout.strip() else p.stderr[-500:])
    text = tmp.read_text(errors="replace") if tmp.exists() else ""
    count = re.search(r"^count (\w+) ", text, re.M)
    n = int(count.group(1), 16) if count else 0
    if not n or "\ntexmem " not in text:
        print(f"rt: d3dcapture FAILED: {n} adapters, texmem {'yes' if 'texmem ' in text else 'no'} "
              f"({tmp}; the display must be awake)")
        return 2
    tmp.replace(D3D_CAPTURE)
    print(f"rt: d3dcapture: {n} adapter(s), {text.count(chr(10))} records -> {D3D_CAPTURE}")
    return 0


def cmd_scenario(a):
    if a.name not in SCENARIOS:
        print("scenarios: " + "; ".join(f"{k}: {v[3]}" for k, v in SCENARIOS.items()))
        return 2 if a.name != "list" else 0
    global GAME_ARGS
    args, keys, timeout, what, fast = SCENARIOS[a.name]
    for k, v in _SCENARIO_ENV.get(a.name, {}).items():
        os.environ.setdefault(k, v)
    if a.fast is None:
        set_clock(fast=fast)
    global PROBE, EXPECT
    if keys or a.keys:
        os.environ["LR2HOOK_KEYCLOCK"] = "active"
    if a.name in _PROBES and not EXPECT:
        PROBE, EXPECT = _PROBES[a.name][0], list(_PROBES[a.name][1])
    if a.keys:
        keys = ",".join(k for k in (keys, a.keys) if k)
    GAME_ARGS = args.split()
    if keys:
        os.environ["LR2HOOK_KEYS"] = keys
    else:
        os.environ.pop("LR2HOOK_KEYS", None)
    _scenario_frames(a.name)
    syms = Syms()
    deny = [f"{int(x, 16):#x}" for d in (a.deny or []) for x in d.split(",") if x]
    if deny:
        os.environ["LR2_RT_DENY"] = ",".join([x for x in os.environ.get("LR2_RT_DENY", "").split(",") if x] + deny)
    text = list_text("allow" if not a.zero else "deny", (), (), not a.zero)
    t0 = datetime.datetime.now()
    r = launch(syms, text, a.timeout or timeout, tag=f"sc-{a.name}", use_cache=not a.fresh, close=CLOSE_WAIT, exe=a.exe)
    wall = (datetime.datetime.now() - t0).total_seconds()
    units = syms.units()
    per = {}
    for o, n in r["hits"].items():
        e = syms.fn.get(o)
        if e:
            per[e[4]] = per.get(e[4], 0) + 1
    total = sum(len(v) for v in units.values())
    exit_state = r.get("close", {}).get("state", "-")
    print(f"scenario {a.name} ({what}): {r['verdict'].upper()} {r['outcome']}; exit {exit_state}; coverage: "
          f"{len(r['hits'])}/{total} hookable functions, {len(per)}/{len(units)} units; wall {wall:.0f} s")
    print("\n".join([L for L in describe(syms, r, top=6) if not L.startswith(("list:", "shots:"))][:40]))
    out = RTDIR / f"scenario-{a.name}.units.txt"
    out.write_text("".join(f"{u} {n}/{len(units.get(u, []))}\n" for u, n in sorted(per.items(), key=lambda kv: -kv[1])))
    print(f"per-unit coverage: {out}")
    if not a.zero and a.exe != "ours" and r["hits"]:
        cov_store(a.name, r, deny)
    if not a.zero and not r.get("cached"):
        secs = r.get("elapsed_ms", 0) / 1000
        if r["verdict"] == "pass":
            outcome = {"CLEAN": "clean exit", "EXIT-CRASH": "crash on exit", "HANG": "hang on exit"}.get(exit_state, "ok")
        elif r["outcome"] in ("CRASH", "RTERR"):
            outcome = f"crash after {secs:.0f} s"
        elif r["outcome"] == "NOT-REACHED":
            outcome = "timeout"
        else:
            outcome = f"{r['outcome'].lower()} after {secs:.0f} s"
        if a.exe == "ours":
            # standalone exe (sb2): every function is ours, there is no hook coverage to count -> null counts
            runtime_row(a.name, r["verdict"] == "pass", outcome, nh=None, fh=None, uh=None, uhit=None, standalone=True)
        else:
            bad = {x for x, _ in read_known_bad()}
            runtime_row(a.name, r["verdict"] == "pass", outcome, nh=r.get("hooks", 0), fh=len(r["hits"]),
                        uh=len([u for u in units if u not in bad]), uhit=len(per))
    return {"pass": 0, "fail": 1}.get(r["verdict"], 2)


CLOSE_WAIT = 60  # scenarios end with a normal close (WM_CLOSE) and wait this long before the kill


# (tools16) Union runtime coverage. Every hooked scenario run (all hooks, original exe) stores the functions that ran
# (original addresses -> call counts) machine-wide in COV_DIR/<scenario>.json, so `rt.sh coverage` can print the
# union over all scenarios from any worktree. The newest run of each scenario replaces the previous one.
COV_DIR = SHARED / "build-hook" / "rtcov"


def cov_store(name, r, deny=()):
    COV_DIR.mkdir(parents=True, exist_ok=True)
    rec = {"scenario": name, "verdict": r["verdict"], "outcome": r["outcome"], "hooks": r.get("hooks", 0),
           "deny": list(deny),
           "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
           "worktree": ROOT.name, "hits": {f"{k:#x}": v for k, v in sorted(r["hits"].items())}}
    f = COV_DIR / f"{name}.json"
    if r["verdict"] != "pass" and f.exists():
        try:
            if json.loads(f.read_text()).get("verdict") == "pass":
                return  # a failed run (flaky early crash, target not reached) never replaces a passing record
        except ValueError:
            pass
    f.write_text(json.dumps(rec, indent=0) + "\n")


def cov_load():
    out = {}
    for f in sorted(COV_DIR.glob("*.json")) if COV_DIR.exists() else []:
        try:
            rec = json.loads(f.read_text())
        except ValueError:
            continue
        rec["hits"] = {int(k, 16): v for k, v in rec.get("hits", {}).items()}
        out[rec.get("scenario", f.stem)] = rec
    return out


def nonexact_set():
    """Original addresses of functions that reccmp scores below 100% (build/reccmp.json of the current tree)."""
    d = json.load(open(ROOT / "build" / "reccmp.json", encoding="utf-8"))
    return {int(e["address"], 16) for e in d["data"]
            if e.get("type") == 1 and not e.get("library") and e.get("matching", 1.0) < 1.0}


def cov_tables(syms, recs, only=None, nonexact=False):
    """(hookable functions, union hit set, per-scenario rows, per-unit never-hit rows). Sizes = the original's bytes
    (ghidra functions.csv), so a unit's never-hit weight is what the byte match alone has to vouch for."""
    osize = dict(zip(syms.ostarts, syms.osizes))
    units = syms.units()
    hookable = {o: u for u, fs in units.items() for o in fs}
    if nonexact:
        ne = nonexact_set()
        hookable = {o: u for o, u in hookable.items() if o in ne}
    union, rows = set(), []
    for name, rec in sorted(recs.items(), key=lambda kv: RUNTIME_ROWS.get(kv[0], (999,))[0]):
        if only and name not in only:
            continue
        h = {o for o in rec["hits"] if o in hookable}
        new = h - union
        union |= h
        rows.append((name, rec["verdict"], len(h), len(new), rec.get("time", "?")))
    per = {}
    for o, u in hookable.items():
        e = per.setdefault(u, [0, 0, 0, []])  # functions, never hit, never-hit bytes, never-hit (bytes, orig, name)
        e[0] += 1
        if o not in union:
            e[1] += 1
            b = osize.get(o, syms.fn[o][3])
            e[2] += b
            e[3].append((b, o, syms.fn[o][5]))
    return hookable, union, rows, per


def cmd_coverage(a):
    syms = Syms()
    recs = cov_load()
    if not recs:
        print(f"rt: no stored scenario results in {COV_DIR}: run `tools/rt.sh scenario <name>` (all hooks) first")
        return 2
    only = set(a.only.split(",")) if a.only else None
    hookable, union, rows, per = cov_tables(syms, recs, only, nonexact=getattr(a, "nonexact", False))
    osize = dict(zip(syms.ostarts, syms.osizes))
    if getattr(a, "nonexact", False):
        print("(restricted to functions below 100% in build/reccmp.json: the equivalent-not-identical tail)")
    tot_b = sum(osize.get(o, syms.fn[o][3]) for o in hookable)
    hit_b = sum(osize.get(o, syms.fn[o][3]) for o in union)
    print(f"union coverage: {len(union)}/{len(hookable)} hookable functions ({100 * len(union) / len(hookable):.1f}%), "
          f"{hit_b}/{tot_b} original bytes ({100 * hit_b / max(tot_b, 1):.1f}%), over {len(rows)} scenarios")
    print("scenario        verdict  hit   new-in-union  stored")
    for name, v, n, new, t in rows:
        print(f"  {name:<13} {v:<7} {n:5d} {new:6d}        {t}")
    nev = sorted(((u, e) for u, e in per.items() if e[1]), key=lambda kv: -kv[1][2])
    print(f"never hit: {sum(e[1] for _, e in nev)} functions in {len(nev)} units ({len([1 for _, e in nev if e[1] == e[0]])} units "
          f"with no function hit); by never-hit bytes:")
    print("  unit                         never/fns  bytes  largest never-hit functions")
    for u, (n, k, b, fl) in nev[:a.top]:
        fl.sort(reverse=True)
        big = ", ".join(f"{nm}" for _, _, nm in fl[:a.fns])
        print(f"  {u:<28} {k:4d}/{n:<4d} {b:6d}  {big}")
    if a.unit:
        for u in map(unit_key, a.unit.split(",")):
            e = per.get(u)
            if not e:
                print(f"{u}: no hookable functions")
                continue
            print(f"{u}: {e[1]}/{e[0]} never hit")
            for b, o, nm in sorted(e[3], reverse=True):
                print(f"  {o:#x} {b:6d} {nm}")
    return 0


# Dashboard rows (PUBLIC page: "our code runs as far as the <reached>"): unique order, short title, `reached` = plain
# noun phrase of the furthest point (no status words), result in `outcome`.
RUNTIME_ROWS = {  # scenario: (order, title, reached when the scenario passes)
    "boot": (1, "Boot, 20 seconds", "intro videos"),
    "menu": (2, "Menu", "front-end main menu"),
    "race": (3, "Arcade race", "20 seconds of an arcade race (Sandy Bay)"),
    "intro": (4, "Intro videos skipped", "front-end main menu"),
    "pause": (5, "Pause menu", "the pause menu of an arcade race"),
    "builder": (6, "Character builder", "adventure mode's character builder"),
    "options": (7, "Options screens", "the game options screens (sound, controls, catch up)"),
    "twoplayer": (8, "2-player race", "a 2-player split-screen arcade race"),
    "demo": (9, "Demo races", "attract-mode demo races on Mars and Arctic (AI only, several laps)"),
    "fullrace": (10, "Full race", "the finish of an arcade race (Sandy Bay, player autosteered) and its results"),
    "adventure": (12, "Adventure", "adventure mode's car builder and driving in the Sandy Bay world"),
    "bossmars": (13, "Mars boss race", "a saved adventure: the jump to Mars and the Mars boss challenge race"),
    "bossarctic": (14, "Arctic boss race", "a saved adventure: the jump to the Arctic and the Arctic boss challenge race"),
    "bonus": (15, "Bonus game", "a saved adventure: the Sandy Bay bonus game"),
    "bossdino": (16, "Dino Island boss race", "a saved adventure: the jump to Dino Island and its boss challenge race"),
    "bosscc": (17, "Xalax boss race", "a saved adventure: the jump to Xalax and its boss challenge race"),
}


def runtime_row(name, passed, outcome, nh, fh, uh, uhit, standalone=False):
    """Update this scenario's row (by order) (read by the dashboard).
    A failed run keeps the previous `reached` (the furthest point is not known automatically).
    standalone: the exe built only from our source (`--exe ours`): order 100 + the hooked row's order, title
    "Standalone: ...", function / unit counts null (no hooks)."""
    if name not in RUNTIME_ROWS:
        return
    order, title, target = RUNTIME_ROWS[name]
    if standalone:
        order, title = 100 + order, "Standalone: " + title[0].lower() + title[1:]
    path = SHARED / "notes" / "progress" / "runtime.json"
    try:
        rows = json.loads(path.read_text()) if path.exists() else []
    except ValueError:
        rows = []
    old = next((x for x in rows if x.get("order") == order), {})
    reached = target if passed else old.get("reached", "start-up")
    row = {"order": order, "scenario": title, "reached": reached, "outcome": outcome, "functions_hooked": nh,
           "functions_hit": fh, "units_hooked": uh, "units_hit": uhit,
           "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
    rows = [x for x in rows if x.get("order") != order] + [row]
    rows.sort(key=lambda x: x.get("order", 99))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("[\n" + ",\n".join(" " + json.dumps(x) for x in rows) + "\n]\n")  # one row per line
    print(f"runtime.json: {title}: {reached} ({outcome})" + ("" if standalone else f"; {fh}/{nh} functions, {uhit}/{uh} units"))


def cmd_play(a):
    """Interactive session for a human: every hookable function (minus known-bad) or --zero, NO scripted
    input (the real keyboard and mouse go to the game untouched), long timeout, normal close at the end."""
    global GAME_ARGS
    os.environ.pop("LR2HOOK_KEYS", None)
    if a.args is not None:
        GAME_ARGS = a.args.split()
    syms = Syms()
    text = list_text("allow" if not a.zero else "deny", (), (), not a.zero)
    print(f"rt: play: {'zero hooks' if a.zero else 'all hooks minus known-bad'}; the window is yours for up to "
          f"{a.minutes} min (close it to end; a crash is captured)")
    r = launch(syms, text, a.minutes * 60, tag="play", use_cache=False, close=CLOSE_WAIT)
    print("\n".join(describe(syms, r)[:40]))
    return 0


def cmd_addr(a):
    syms = Syms()
    for x in a.addresses:
        v = int(x, 16)
        print(f"{v:#010x} {syms.owner(v, 0x10000000)}")
    return 0


def cmd_status(a):
    kb = read_known_bad()
    print(f"known-bad ({len(kb)}, {KNOWN_BAD}):")
    for x, why in kb:
        print(f"  {x}  # {why}")
    if (BDIR / "lr2hook.tbl").exists():
        syms = Syms()
        units = syms.units()
        bad = {x for x, _ in kb}
        nf = sum(len(v) for u, v in units.items() if u not in bad)
        print(f"known-good: {len([u for u in units if u not in bad])} units / {nf} hookable functions "
              f"(everything not on the known-bad list)")
    else:
        print("no build: run `tools/rt.sh build`")
    if HISTORY.exists():
        rows = HISTORY.read_text().splitlines()[-a.last:]
        print(f"last {len(rows)} launches ({HISTORY}):")
        for line in rows:
            h = json.loads(line)
            print(f"  {h['time']} {h['tag']:8} {h['verdict']:5} {h['outcome']:6} hooks {h['hooks']} hit {h['hit']}  "
                  f"{h['list'][:70]}")
    return 0


EXE_HELP = ("ours: the test run is OUR standalone exe (build/LEGORacers2.exe, tools/sb.py) instead of the original "
            "with hooks; references stay the zero-hook original")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import stalecheck
    stalecheck.warn("rt")

    def clock_args(p):
        p.add_argument("--speed", default=None, help="game clocks run X times faster than wall time (e.g. 4)")
        p.add_argument("--fixed-step", dest="fixed_step", default=None,
                       help="deterministic fake clock: microseconds of game time per presented frame (e.g. 16667)")
        p.add_argument("--fast", dest="fast", action="store_true", default=None,
                       help="fast start: the movie player returns at once (no intro movies)")
        p.add_argument("--no-fast", dest="fast", action="store_false")
        p.add_argument("--keyclock", default=None, help="active: key times count frames (<= 50 ms each), robust to "
                       "load speed; game (default): game time")
        p.add_argument("--probe", default=None, help='game memory read at the timeout, e.g. "0x554450;0x554474>0x58"')
        p.add_argument("--expect", action="append", default=None,
                       help='pass also requires a probed value, e.g. 0x554450=4 (else outcome NOT-REACHED)')
        p.add_argument("--frames", type=int, default=None,
                       help="with --fixed-step: the run ends at this presented frame (default: the scenario's frame "
                       "budget, else --timeout seconds of game time); the wall clock is only a safety cap")
        p.add_argument("--refresh-ref", dest="refresh_ref", action="store_true",
                       help="relaunch the zero-hook references instead of using the machine-wide reference cache")
        p.add_argument("--headless", dest="headless", action="store_true", default=None,
                       help="(nd1) null Direct3D 8: no display needed, nothing rendered (draw traces and state traces as "
                       "on the real device; screenshots are black, so pixel checks are skipped). Default: env RT_HEADLESS=1")
        p.add_argument("--real-display", dest="headless", action="store_false",
                       help="the real Direct3D device (needs the display awake; the only mode with pixels)")
    sub.add_parser("build")
    p = sub.add_parser("d3dcapture", help="(nd1) record the real Direct3D 8 answers for --headless (display awake)")
    p.add_argument("--scenario", default="race")
    p = sub.add_parser("run")
    clock_args(p)
    p.add_argument("--keys", default=None, help='scripted input, e.g. "3:ESC,6.5:ENTER,8:DOWN:500" (seconds:key[:hold ms])')
    p.add_argument("--args", default=None, help="game command line (default: $LR2_GAME_ARGS or /windowed)")
    p.add_argument("--all", action="store_true", help="default allow (every hookable function)")
    p.add_argument("--allow", action="append", default=[])
    p.add_argument("--deny", action="append", default=[])
    p.add_argument("--known-bad", action="store_true", help="deny everything on hook/lr2hook_known_bad.txt")
    p.add_argument("--timeout", type=int, default=DEFAULT_TIMEOUT)
    p.add_argument("--shot", action="store_true", help="screenshot of the game window at the timeout (PNG)")
    p.add_argument("--nodll", action="store_true")
    p.add_argument("--fresh", action="store_true", help="ignore the result cache")
    p.add_argument("--units", action="store_true", help="per-unit hit summary (build-hook/rt/run.units.txt)")
    p.add_argument("--exe", default="orig", choices=["orig", "ours"], help=EXE_HELP)
    p.add_argument("--shots", default=None, help='back-buffer screenshots at these times (s), e.g. 20,30,45 (+ at the timeout), or "every:N"')
    p.add_argument("--shot-every", type=float, default=0, help="screenshot every N s")
    p.add_argument("--burst", default=None, help="frames per screenshot time point: n:ms (default 1)")
    p.add_argument("--trace-at", default=None, help="draw-call trace of the frame after these times (s)")
    p.add_argument("--trace-frames", default=None, help="draw-call trace of these frames (Present count)")
    p.add_argument("--trace-n", type=int, default=1, help="consecutive frames per trace point")
    p = sub.add_parser("bisect")
    clock_args(p)
    p.add_argument("--keys", default=None, help='scripted input, e.g. "3:ESC,6.5:ENTER,8:DOWN:500" (seconds:key[:hold ms])')
    p.add_argument("--args", default=None, help="game command line (default: $LR2_GAME_ARGS or /windowed)")
    p.add_argument("--from", dest="frm", default="known-good")
    p.add_argument("--max", type=int, default=40, help="launch budget for this invocation")
    p.add_argument("--timeout", type=int, default=DEFAULT_TIMEOUT)
    p.add_argument("--reset", action="store_true", help="drop the result cache first")
    p.add_argument("--repeat", type=int, default=1, help="launches per configuration (fails if any fails; "
                   "--visual: differs only if all differ)")
    p.add_argument("--visual", default=None, metavar="SCENARIO",
                   help="failure = screenshots/draw trace differ from zero hooks in this scenario (tools/rtvisual.py)")
    p.add_argument("--shots", default=None)
    p.add_argument("--burst", default=None)
    p.add_argument("--oracle", default="both", choices=["trace", "pixels", "both"])
    p.add_argument("--only", default=None, help="--visual trace oracle: only these categories count, e.g. pos,col")
    p.add_argument("--ignore-states", action="store_true", help="--visual: state-only differences do not count")
    p.add_argument("--state", default=None,
                   help="rt4: fail = the race trace deviates from the zero-hook reference (exact: any field beyond "
                        "the zero-hook spread; coarse: player position/velocity beyond 3 m or 3 m/s; speed: the player's top speed "
                        "> 1.3 x the reference's + 10 mph; field:NAME[,NAME]: these trace columns differ, e.g. field:r0.place); "
                        "use with --scenario race")
    p.add_argument("--scenario", default=None, help="take keys / args / env / clock / timeout / probe from this scenario (--state: default race; "
                   "without --state (tools16): bisect that scenario's crash or unreached probe)")
    p.add_argument("--ref-runs", dest="ref_runs", type=int, default=2, help="zero-hook reference runs (--state)")
    p = sub.add_parser("unit")
    clock_args(p)
    p.add_argument("--keys", default=None, help='scripted input, e.g. "3:ESC,6.5:ENTER,8:DOWN:500" (seconds:key[:hold ms])')
    p.add_argument("--args", default=None, help="game command line (default: $LR2_GAME_ARGS or /windowed)")
    p.add_argument("unit")
    p.add_argument("--timeout", type=int, default=DEFAULT_TIMEOUT)
    p.add_argument("--isolated", action="store_true")
    p = sub.add_parser("ramp")
    p.add_argument("--keys", default=None, help='scripted input, e.g. "3:ESC,6.5:ENTER,8:DOWN:500" (seconds:key[:hold ms])')
    p.add_argument("--levels", default="1,2,4,8")
    p.add_argument("--timeout", type=int, default=20)
    p.add_argument("--all", action="store_true", help="default allow minus known-bad (else zero hooks)")
    p.add_argument("--nodll", action="store_true")
    p.add_argument("--args", default=None)
    p = sub.add_parser("show")
    p.add_argument("run", help="a directory under build-hook/rt/runs (name or path)")
    p.add_argument("--unit", default=None, help="list the hit functions of these units (comma-separated)")
    p.add_argument("--top", type=int, default=8)
    p = sub.add_parser("scenario")
    clock_args(p)
    p.add_argument("name", help="boot | intro | menu | race | list")
    p.add_argument("--timeout", type=int, default=0)
    p.add_argument("--zero", action="store_true", help="zero hooks (original code) for comparison")
    p.add_argument("--deny", action="append", default=[], help="(tools16) also run these original addresses "
                   "unhooked, e.g. --deny 0x439bd0 (comma list or repeated): look past a known crash")
    p.add_argument("--shots", default=None, help='back-buffer screenshots: "5,12.5,30" (seconds) or "every:N"')
    p.add_argument("--keys", default=None, help="extra scripted keys appended to the scenario's own")
    p.add_argument("--fresh", action="store_true")
    p.add_argument("--exe", default="orig", choices=["orig", "ours"], help=EXE_HELP)
    import rtvisual
    rtvisual.add_args(sub)
    p = sub.add_parser("play", help="interactive: all hooks, real keyboard/mouse, long timeout, normal close")
    clock_args(p)
    p.add_argument("--zero", action="store_true", help="zero hooks (original code)")
    p.add_argument("--minutes", type=int, default=60)
    p.add_argument("--args", default=None)
    p = sub.add_parser("statediff", help="rt4: per-frame game state, zero hooks vs a hook set: first divergence")
    clock_args(p)
    p.add_argument("name", nargs="?", default="race", help="scenario (race)")
    p.add_argument("--allow", action="append", default=[])
    p.add_argument("--deny", action="append", default=[])
    p.add_argument("--zero-runs", dest="ref_runs", type=int, default=2, help="zero-hook runs (determinism check)")
    p.add_argument("--every", type=int, default=2, help="sample every N frames")
    p.add_argument("--timeout", type=int, default=0)
    p.add_argument("--fresh", action="store_true")
    p.add_argument("--keys", default=None, help="extra scripted keys appended to the scenario's own")
    p.add_argument("--show", type=float, default=5.0, help="timeline step (s of race time)")
    p.add_argument("--only-zero", action="store_true", help="only the zero-hook runs (determinism)")
    p.add_argument("--exe", default="orig", choices=["orig", "ours"], help=EXE_HELP)
    p.add_argument("--close", action="store_true", help="the test run ends with a normal close (the scenario's "
                   "clean-exit check; tools/rtgate.py)")
    p.add_argument("--json", default=None, help="write verdict / exit / first divergence to this file (rtgate)")
    p.add_argument("--verify-ref", dest="verify_ref", action="store_true",
                   help="one more fresh zero-hook launch must be identical to the (cached) reference")
    p = sub.add_parser("coverage", help="(tools16) union coverage over the stored scenario runs + never-hit table")
    p.add_argument("--top", type=int, default=60, help="units in the never-hit table")
    p.add_argument("--fns", type=int, default=4, help="never-hit functions named per unit")
    p.add_argument("--unit", default=None, help="list every never-hit function of these units (comma-separated)")
    p.add_argument("--only", default=None, help="union over these scenarios only (comma-separated)")
    p.add_argument("--nonexact", action="store_true", help="only functions below 100%% in build/reccmp.json (the equivalent tail)")
    p = sub.add_parser("addr")
    p.add_argument("addresses", nargs="+")
    p = sub.add_parser("status")
    p.add_argument("--last", type=int, default=10)
    a = ap.parse_args()
    global GAME_ARGS, SHOTS
    if a.cmd == "scenario" and a.shots:  # (run/visual/bisect --shots: tools/rtvisual.py time points)
        SHOTS = a.shots
    if getattr(a, "args", None) is not None:
        GAME_ARGS = a.args.split()
    if getattr(a, "keys", None):
        os.environ["LR2HOOK_KEYS"] = a.keys  # read by lr2hook.dll; part of the result-cache key
    set_clock(getattr(a, "speed", None), getattr(a, "fixed_step", None), getattr(a, "fast", None))
    if a.cmd not in ("d3dcapture", "build", "status", "addr", "show", "coverage"):  # (nd1) these launch nothing
        set_headless(getattr(a, "headless", None))
    global PROBE, EXPECT
    if getattr(a, "keyclock", None):
        os.environ["LR2HOOK_KEYCLOCK"] = a.keyclock
    global FRAMES, REFRESH_REF
    if getattr(a, "frames", None):
        FRAMES = a.frames
    if getattr(a, "refresh_ref", False):
        REFRESH_REF = True
    if getattr(a, "probe", None):
        PROBE = a.probe
    if getattr(a, "expect", None):
        EXPECT = a.expect
        if not PROBE:
            PROBE = ";".join(c.split("=")[0].rstrip("!") for c in EXPECT)
    import rtvisual
    rtvisual.rt = sys.modules[__name__]
    if a.cmd == "bisect" and a.visual:
        return rtvisual.cmd_bisect_visual(a)
    return {"visual": rtvisual.cmd_visual, "build": cmd_build, "d3dcapture": cmd_d3dcapture, "run": cmd_run, "bisect": cmd_bisect, "unit": cmd_unit, "status": cmd_status, "addr": cmd_addr, "coverage": cmd_coverage, "ramp": cmd_ramp, "show": cmd_show, "scenario": cmd_scenario, "statediff": cmd_statediff, "play": cmd_play, "interactive": cmd_play}[a.cmd](a)


# ---------------------------------------------------------------- state traces (rt4; tools/rtstate.py)
STATE_FIXED_STEP = "33333"  # us per frame (30 fps: half the frames to render per game second): the deterministic clock statediff / bisect --state use by default


def scenario_env(name, extra_keys=None, fixed_step=True):
    """Set the environment of scenario `name` (keys, args, fast start, key clock, probe) for later launches;
    with fixed_step the deterministic clock (and main-thread timers) unless --fixed-step / --speed were given.
    Returns the scenario's timeout."""
    global GAME_ARGS, PROBE, EXPECT
    if name not in SCENARIOS:
        die(f"unknown scenario {name}")
    args, keys, timeout, what, fast = SCENARIOS[name]
    for k, v in _SCENARIO_ENV.get(name, {}).items():
        os.environ.setdefault(k, v)
    if "LR2HOOK_FASTSTART" not in os.environ and fast:
        set_clock(fast=True)
    if keys or extra_keys:
        os.environ.setdefault("LR2HOOK_KEYCLOCK", "active")
    if name in _PROBES and not EXPECT:
        PROBE, EXPECT = _PROBES[name][0], list(_PROBES[name][1])
    if extra_keys:
        keys = ",".join(k for k in (keys, extra_keys) if k)
    GAME_ARGS = args.split()
    if keys:
        os.environ["LR2HOOK_KEYS"] = keys
    if fixed_step and "LR2HOOK_FIXEDSTEP" not in os.environ and "LR2HOOK_SPEED" not in os.environ:
        os.environ["LR2HOOK_FIXEDSTEP"] = STATE_FIXED_STEP
    _scenario_frames(name)
    return timeout


def _scenario_frames(name):
    """Fixed-step clock and no --frames: the scenario's frame budget (FIXED_FRAMES) at 33333 us per frame, scaled
    to the step in use (the same game time)."""
    global FRAMES
    step = os.environ.get("LR2HOOK_FIXEDSTEP")
    if FRAMES is None and step and name in FIXED_FRAMES:
        FRAMES = int(round(FIXED_FRAMES[name] * 33333 / int(float(step))))


def state_setup(every):
    import rtstate
    global TRACE, TRACE_EVERY
    fields = rtstate.race_fields()
    TRACE, TRACE_EVERY = rtstate.spec_text(fields), every
    return rtstate, fields


def state_refs(syms, timeout, n, fresh=False):
    """n zero-hook runs (separate cache entries) in parallel -> results."""
    text = list_text("deny")
    texts = [text + (f"# ref {k}\n" if k else "") for k in range(n)]
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, min(SLOTS, n))) as ex:
        return list(ex.map(lambda t: launch(syms, t, timeout, "ref", use_cache=not fresh, shared_ref=True), texts))


COARSE_TOL = {"pos": 3.0, "vel": 3.0}  # coarse oracle: player position (m) / velocity (m/s) beyond these


def state_oracle(syms, a, bis):
    """bisect --state: build the zero-hook reference, return r -> deviates?"""
    timeout = scenario_env(a.scenario or "race")
    if a.timeout == DEFAULT_TIMEOUT:
        a.timeout = timeout
        bis.timeout = timeout
    rs, fields = state_setup(5 if a.state in ("coarse", "speed") else 2)
    refs = state_refs(syms, a.timeout, max(1, a.ref_runs))
    tr = [rs.load(r.get("trace", ""), fields) for r in refs]
    if any(r["verdict"] != "pass" for r in refs) or any(not t for t in tr):
        die("zero-hook reference runs failed or wrote no trace: " + ", ".join(r["outcome"] for r in refs))
    tol, n = rs.spread(tr, fields)
    if tol is None:
        die("a zero-hook reference run never reached the race")
    noisy = {k: v for k, v in tol.items() if v > 0}
    print(f"state reference: {len(refs)} zero-hook runs, {n} race samples compared; "
          f"{len(noisy)} float columns vary between them"
          + (f" (max {max(noisy.values()):.4g})" if noisy else " (bit-identical)"), flush=True)
    cols = rs.columns(fields)
    if a.state == "first":
        # the earliest divergence of the whole hook set (absolute frames, runs are deterministic); a configuration
        # fails when it diverges at that frame or earlier: bisects to the function behind the FIRST difference
        items = resolve_set(syms, a.frm)
        full = launch(syms, list_text("deny", items, (), True, except_items=items), a.timeout, "first")
        d, _ = rs.diff(tr[0], rs.load(full.get("trace", ""), fields), fields, tol=tol, align="frame")
        if not d or d["kind"] != "value":
            die(f"the full set does not diverge from the reference ({d})")
        limit = d["frame_ref"]
        print(f"first-divergence oracle: the full set diverges at frame {limit}: {_fmt_div(d)}", flush=True)

        def dev_first(r):
            t = rs.load(r.get("trace", ""), fields)
            if not t or t[-1][0] < limit:
                # (rt5) the run ended (timeout on a busy machine) before the deciding frame: not an answer
                print(f"  inconclusive: trace ends at frame {t[-1][0] if t else None} < {limit}", flush=True)
                return None
            e, _ = rs.diff(tr[0], t, fields, tol=tol, align="frame")
            if e and (e["kind"] != "value" or e["frame_ref"] <= limit):
                print("  deviates: " + _fmt_div(e), flush=True)
                return True
            return False
        return dev_first
    if a.state.startswith("field:"):
        want = set(a.state[6:].split(","))
        names = {c for c, _ in cols}
        if not want <= names:
            die(f"unknown trace columns: {sorted(want - names)}")
        # rtstate.diff: a float column may differ by its tol; an int column may differ only when it has a tol key
        ftol = {}
        for c, t in cols:
            if c in want:
                if t == "f":
                    ftol[c] = tol.get(c, 0.0)
            else:
                ftol[c] = float("inf") if t == "f" else 0

        def dev_field(r):
            t = rs.load(r.get("trace", ""), fields)
            d, _ = rs.diff(tr[0], t, fields, tol=ftol)
            if d:
                print("  deviates: " + _fmt_div(d), flush=True)
            return d is not None
        return dev_field
    if a.state == "speed":
        ix = rs.col_index(fields)

        def top(t):
            k0 = rs.race_start(t, ix)
            return max((rs.speed(v, ix) or 0.0) for _, _, v in t[k0:]) if k0 is not None else None
        ref_top = top(tr[0])
        limit = ref_top * 1.3 + 10
        print(f"speed oracle: reference top speed {ref_top:.1f} mph; fail above {limit:.1f} mph", flush=True)

        def dev_speed(r):
            t = top(rs.load(r.get("trace", ""), fields))
            if t is None or t > limit:
                print(f"  deviates: top speed {t if t is None else round(t, 1)} mph", flush=True)
                return True
            return False
        return dev_speed
    if a.state == "coarse":
        # only the player's position / velocity count (ints such as laps or checkpoints do not)
        ctol = {c: float("inf") for c, _ in cols}
        for c, _ in cols:
            if c.startswith(("r0.pos", "r0.vel")):
                ctol[c] = max(COARSE_TOL[c.split(".")[1]], 3 * tol.get(c, 0.0))
        ints_ok = {c: 0 for c, t in cols if t != "f"}  # any int difference allowed
        ctol.update(ints_ok)

        def dev(r):
            t = rs.load(r.get("trace", ""), fields)
            d, _ = rs.diff(tr[0], t, fields, tol=ctol)
            if d:
                print("  deviates: " + _fmt_div(d), flush=True)
            return d is not None
        return dev

    def dev_exact(r):
        t = rs.load(r.get("trace", ""), fields)
        d, _ = rs.diff(tr[0], t, fields, tol=tol)
        return d is not None
    return dev_exact


def cmd_statediff(a):
    """Zero hooks (a.ref_runs times) vs the hook set: first frame / field that diverges."""
    syms = Syms()
    timeout = scenario_env(a.name, a.keys)
    if a.timeout:
        timeout = a.timeout
    rs, fields = state_setup(a.every)
    print(f"statediff {a.name}: clock {os.environ.get('LR2HOOK_FIXEDSTEP', '-')} us/frame fixed step, "
          f"speed {os.environ.get('LR2HOOK_SPEED', '1')}, key clock {os.environ.get('LR2HOOK_KEYCLOCK', 'game')}, "
          f"every {a.every} frames, {len(rs.columns(fields))} dwords per sample", flush=True)
    refs = state_refs(syms, timeout, max(1, a.ref_runs), a.fresh)
    tr = [rs.load(r.get("trace", ""), fields) for r in refs]
    ix = rs.col_index(fields)
    js = {"verdict": None, "outcome": None, "exit": None, "first_frame": None, "field": None, "samples": None,
          "ref_problem": None, "refs_cached": sum(1 for r in refs if r.get("ref_cached")),
          "frames": FRAMES or frame_stop(timeout)[0]}

    def out_json():
        if getattr(a, "json", None):
            Path(a.json).write_text(json.dumps(js, indent=1, sort_keys=True) + "\n")
    bad = [f"#{k} {r['verdict']} {r['outcome']}" for k, (r, t) in enumerate(zip(refs, tr))
           if r["verdict"] != "pass" or not t or rs.race_start(t, ix) is None]
    if bad:
        js["ref_problem"] = "zero-hook reference runs failed or never reached the race: " + ", ".join(bad)
    for k, (r, t) in enumerate(zip(refs, tr)):
        k0 = rs.race_start(t, ix)
        print(f"zero #{k}: {r['verdict'].upper()} {r['outcome']}, {len(t)} samples, race from frame "
              f"{t[k0][0] if k0 is not None else '-'}; trace {r.get('trace', '-')}")
    # rng1 / rng3 (cosmetic generators: effects, sound) may follow real-time sound playback: not compared here
    cosmetic = {"rng1": 0, "rng3": 0}
    for k in range(1, len(tr)):
        d, info = rs.diff(tr[0], tr[k], fields, tol=cosmetic)
        dabs, _ = rs.diff(tr[0], tr[k], fields, tol=cosmetic, align="frame")
        print(f"zero #0 vs zero #{k}: " + (f"IDENTICAL over {info.get('compared')} race samples (rng1/rng3 not compared)" if not d else
                                           "DIFFERENT: " + _fmt_div(d))
              + ("; absolute frames identical" if not dabs else "; absolute frames: " + _fmt_div(dabs)))
        if d or dabs:
            js["ref_problem"] = js["ref_problem"] or f"zero #0 vs zero #{k} differ: " + _fmt_div(d or dabs)
    if getattr(a, "verify_ref", False) and not js["ref_problem"]:
        # (perfA) the cached reference must still be what a fresh zero-hook launch produces (ship-level check of the
        # machine-wide reference cache: a stale reference would make a zero-divergence check pass silently)
        v = launch(syms, list_text("deny") + "# verify-ref\n", timeout, "verify-ref", use_cache=False)
        tv = rs.load(v.get("trace", ""), fields)
        dv, iv = rs.diff(tr[0], tv, fields, tol=cosmetic, align="frame")
        print(f"verify-ref: fresh zero-hook run {v['verdict'].upper()} {v['outcome']}: "
              + (f"IDENTICAL to the reference over {iv.get('compared')} samples" if not dv and tv else
                 "DIFFERENT: " + (_fmt_div(dv) if dv else "no trace")), flush=True)
        if dv or not tv or v["verdict"] != "pass":
            js["ref_problem"] = "the cached reference differs from a fresh zero-hook run (rerun with --refresh-ref)"
    tol, n = rs.spread(tr, fields) if len(tr) > 1 else ({}, 0)
    if tol:
        noisy = sorted(((v, c) for c, v in tol.items() if v > 0), reverse=True)
        if noisy:
            print(f"zero-hook spread: {len(noisy)} float columns vary; largest: "
                  + ", ".join(f"{c} {v:.4g}" for v, c in noisy[:6]))
    print("zero-hook timeline (player = racer 0):")
    print("\n".join(rs.summary(tr[0], fields, every_s=a.show)))
    if a.only_zero:
        out_json()
        return 0
    allow = sum((x.split(",") for x in a.allow), [])
    deny = sum((x.split(",") for x in a.deny), [])
    text = list_text("deny" if allow else "allow", allow, deny, True, except_items=allow)
    r = launch(syms, text, timeout, tag="statediff", use_cache=not a.fresh, exe=a.exe,
               close=CLOSE_WAIT if getattr(a, "close", False) else None)
    t = rs.load(r.get("trace", ""), fields)
    exit_state = r.get("close", {}).get("state", "-")
    print(f"{'OUR STANDALONE EXE' if a.exe == 'ours' else 'hooks'} ({r.get('hooks', 0)} enabled): {r['verdict'].upper()} {r['outcome']}, "
          f"exit {exit_state}, {len(t)} samples; trace {r.get('trace', '-')}")
    print("\n".join(rs.summary(t, fields, every_s=a.show)))
    d, info = rs.diff(tr[0], t, fields, tol=tol or None)
    print(("SAME as zero hooks over %s race samples" % info.get("compared")) if not d else
          "FIRST DIVERGENCE (race-aligned): " + _fmt_div(d))
    dabs, _ = rs.diff(tr[0], t, fields, tol=tol or None, align="frame")
    if dabs:
        print("first divergence (absolute frames): " + _fmt_div(dabs))
    js.update(verdict=r["verdict"], outcome=r["outcome"], exit=exit_state, samples=info.get("compared"),
              trace=r.get("trace"), field=d["field"] if d and d["kind"] == "value" else None)
    if not d:
        js["first_frame"] = 10 ** 9
    elif d["kind"] == "value":
        js["first_frame"] = d["frame_ref"]
    elif d.get("detail") == "other":  # the test run never reached the race: a failure, frame 0
        js["first_frame"] = 0
    out_json()
    return 0 if not d else 1


def _fmt_div(d):
    if d["kind"] == "no-race":
        return f"no race in the {d['detail']} trace"
    return (f"sample {d['sample']} (frame {d['frame_ref']} / {d['frame_other']}) field {d['field']}: "
            f"ref {d['ref']!r} vs {d['other']!r}")


if __name__ == "__main__":
    sys.exit(main())
