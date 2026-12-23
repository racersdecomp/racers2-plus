"""Game-state traces of the harness: per-frame dumps of chosen game state, read by lr2tap's Present tap (LR2HOOK_TRACE).
tools/port.py compares them.

A trace spec is a list of fields. Each field is "name expr count type": expr as the launcher's --probe ("A" =
address A, "A>OFF>OFF2" = dword at A + OFF, dword there + OFF2, ...), count dwords read there, type f (float) or
i (int / pointer / bits). The DLL writes one line per sampled frame: "<frame> <key clock ms> <hex>..." with "?"
for unreadable dwords.

Structures (src/): the race manager is the Game Manager member at 0x554474 (+0x58 state, 2 = racing); its
cCheckPointSupervisor at +0x64 holds m_racerCount (+0x138) and sRacerProgress m_racers[8] (+0x140, 0x44 each:
racer pointer, last position, checkpoint, next checkpoint, distance, direction, lap, laps, progress, flags,
place, lap timer). The racer is a cGeneralMobile = cObject (0x58) + cMobilePhysics: rotation +0x68, position
+0x78, momentum +0x100, velocity +0x118 (m/s; the HUD shows |v| * 2.2374 mph), angular velocity +0x124.
Random generators: the cRandom static at [0x679e94] (seeds at +0x10, +0x24, +0x30, +0x3c).
"""

import os
import struct

SUP = "0x554474>0x64"  # the checkpoint supervisor

# (field suffix, offset chain after the racer record, count, type)
_RACER = [
    ("prog", "", 17, "i"),          # the whole sRacerProgress (types fixed up in field_types)
    ("rot", ">0x68", 4, "f"),
    ("pos", ">0x78", 3, "f"),
    ("vel", ">0x118", 3, "f"),
    ("angvel", ">0x124", 3, "f"),
]
# sRacerProgress dword types: racer, lastPos x3, checkpoint, next, distance, direction x3, valid, lap, laps,
# progress, flags, place, timer
_PROG_TYPES = "ifffiiffffiiifiii"
_PROG_NAMES = ["racer", "lastx", "lasty", "lastz", "cp", "nextcp", "dist", "dirx", "diry", "dirz", "dirvalid", "lap",
               "laps", "progress", "flags", "place", "timer"]


def race_fields(racers=8):
    f = [("mode", "0x554450", 1, "i"), ("racestate", "0x554474>0x58", 1, "i"),
         ("nracers", SUP + ">0x138", 1, "i"), ("nhuman", SUP + ">0x13c", 1, "i"),
         ("rng", "0x679e94>0x10", 1, "i"), ("rng1", "0x679e94>0x24", 1, "i"), ("rng2", "0x679e94>0x30", 1, "i"),
         ("rng3", "0x679e94>0x3c", 1, "i")]
    for i in range(racers):
        rec = f"{SUP}>{0x140 + i * 0x44:#x}"
        for suf, chain, n, t in _RACER:
            if suf == "prog":
                f.append((f"r{i}.prog", rec, n, _PROG_TYPES))
            else:
                # rec>OFF = (the record's first dword, the racer pointer) + OFF
                f.append((f"r{i}.{suf}", rec + chain, n, t))
    # Extra fields for one investigation (sb2): LR2_TRACE_EXTRA = file of lines "name expr count type"
    # (type: one letter for all dwords, i or f). "R0" in expr = racer 0's record. Changes the cache key.
    extra = os.environ.get("LR2_TRACE_EXTRA")
    if extra:
        for ln in open(extra):
            t = ln.split()
            if len(t) == 4 and not ln.startswith("#"):
                f.append((t[0], t[1].replace("R0", f"{SUP}>0x140"), int(t[2], 0), t[3]))
    return f


def object_fields():
    """The trace columns the objects add (tools/rtobjects.py): count and hash per class, and the unclassified count.
    No expression, so not in spec_text: the hook gets them from the table (LR2HOOK_OBJECTS)."""
    import rtobjects
    return [(f"o.{c['name']}", None, 2, "ii") for c in rtobjects.load()] + [("o.other", None, 1, "i")]


def spec_text(fields):
    return "".join(f"{name} {expr} {n}\n" for name, expr, n, _ in fields if expr)


def columns(fields):
    """Flat column list [(name, type)] matching the dwords of a trace line."""
    cols = []
    for name, expr, n, t in fields:
        if name.endswith(".prog"):
            base = name[:-5]
            cols += [(f"{base}.{_PROG_NAMES[k]}", _PROG_TYPES[k]) for k in range(n)]
        elif n == 1:
            cols.append((name, t[0]))
        else:
            sub = ["n", "hash"] if expr is None else "xyzw" if n <= 4 else None
            cols += [(f"{name}.{sub[k] if sub else k}", t[0] if len(t) == 1 else t[k]) for k in range(n)]
    return cols


def _dec(h, t):
    if h == "?":
        return None
    v = int(h, 16)
    if t == "f":
        return struct.unpack("<f", struct.pack("<I", v))[0]
    return v


# (rt8) cRandom's COSMETIC generators, never compared: m_float1 (rng1, +0x24) and m_int1 (rng3, +0x3c). Their draw
# count differed between zero-hook runs of the same build (two families, no code change). One cause found (rt8):
# the game draws only while GetActiveWindow() is its window, so focus changes skipped draw-time code (particles etc.
# draw cosmetic randoms); lr2hook now reports the game window as active in fixed-step runs. Other real-time sources
# (audio playback: rt4 "follows sound playback") are not virtualised, so the columns stay excluded. The game
# itself treats them as cosmetic: cGameManager saves / restores only m_float0 / m_int0 (rng / rng2, +0x40/+0x44, the
# gameplay generators used by the AI, pickups, corkscrew); m_float1 / m_int1 feed particles, camera shake, minifig
# idle animations, HUD icons, voice picks. Any gameplay consequence of a cosmetic draw still shows in the compared
# physics / progress columns. Evidence: sp1's standalone race traces split into two families at frame 964 (rng1 64
# draws apart) and 1060 (rng3 2 draws apart), every other column identical over the whole 3600-frame window.
COSMETIC = ("rng1", "rng3")


def _ignore(name):
    # pointers differ between runs only by allocation order; the racer pointer and timer are identity, not state
    return name.endswith((".racer", ".timer")) or name in COSMETIC
