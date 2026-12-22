"""Game-state traces for the runtime harness (worker rt4): per-frame dumps of chosen game state, read by lr2hook's
Present tap (LR2HOOK_TRACE), and their comparison (rt.sh statediff, rt.sh bisect --state).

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

import math
import os
import struct

SUP = "0x554474>0x64"  # the checkpoint supervisor
MPH = 2.2374146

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


def load(path, fields):
    """-> list of (frame, keyms, [values]) decoded by column type."""
    cols = columns(fields)
    rows = []
    try:
        text = open(path).read()
    except OSError:
        return rows
    for line in text.splitlines():
        p = line.split()
        if len(p) != 2 + len(cols):
            continue  # a line cut short by the kill at the end
        rows.append((int(p[0]), int(p[1]), [_dec(h, c[1]) for h, c in zip(p[2:], cols)]))
    return rows


def col_index(fields):
    return {c[0]: i for i, c in enumerate(columns(fields))}


def race_start(rows, ix):
    """Index of the first sample in the race (mode 4, race state 2; 3 = an attract-mode demo race), or None.
    (rt9) Game mode 3 (the adventure world: foyer / explore, no race manager) counts as the start too."""
    m, s = ix["mode"], ix["racestate"]
    for k, (_, _, v) in enumerate(rows):
        if (v[m] == 4 and v[s] in (2, 3)) or v[m] == 3:
            return k
    return None


def speed(v, ix, r=0):
    a = [v[ix[f"r{r}.vel.{c}"]] for c in "xyz"]
    if any(x is None for x in a):
        return None
    return math.sqrt(sum(x * x for x in a)) * MPH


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


def diff(ref, other, fields, tol=None, align="race"):
    """First divergence of `other` from `ref` (traces as load() returns them). align: race (race-relative
    samples) or frame (absolute frames). tol: {column: max abs difference allowed} (default exact).
    Returns (None, info) if equal over the common span, else ({...first divergence...}, info)."""
    ix = col_index(fields)
    cols = columns(fields)
    if align == "race":
        a0, b0 = race_start(ref, ix), race_start(other, ix)
        info = {"ref_race_frame": ref[a0][0] if a0 is not None else None,
                "other_race_frame": other[b0][0] if b0 is not None else None}
        if a0 is None or b0 is None:
            return ({"kind": "no-race", "detail": "ref" if a0 is None else "other"}, info)
        A, B = ref[a0:], other[b0:]
    else:
        info = {}
        bm = {r[0]: r for r in other}
        A = [r for r in ref if r[0] in bm]
        B = [bm[r[0]] for r in A]
    n = min(len(A), len(B))
    info["compared"] = n
    for k in range(n):
        va, vb = A[k][2], B[k][2]
        for i, (name, t) in enumerate(cols):
            if _ignore(name):
                continue
            x, y = va[i], vb[i]
            if x == y:
                continue
            if x is None or y is None:
                bad = (tol or {}).get(name) != float("inf")
            elif t == "f":
                if math.isnan(x) and math.isnan(y):
                    continue
                lim = (tol or {}).get(name, 0.0)
                bad = not (abs(x - y) <= lim)
            else:
                bad = (tol or {}).get(name) is None
            if bad:
                return ({"kind": "value", "sample": k, "frame_ref": A[k][0], "frame_other": B[k][0], "field": name,
                         "ref": x, "other": y}, info)
    return (None, info)


def spread(runs, fields, align="race"):
    """Per-column max abs difference between several reference runs (race-aligned): the zero-hook noise."""
    ix = col_index(fields)
    cols = columns(fields)
    starts = [race_start(r, ix) if align == "race" else 0 for r in runs]
    if any(s is None for s in starts):
        return None, 0
    segs = [r[s:] for r, s in zip(runs, starts)]
    n = min(len(s) for s in segs)
    tol = {}
    for i, (name, t) in enumerate(cols):
        if t != "f":
            # an int column that differs between the reference runs is noise (e.g. rng1, the cosmetic generator:
            # it follows sound playback, which runs on real time): ignored
            if not _ignore(name) and any(len({s[k][2][i] for s in segs}) > 1 for k in range(n)):
                tol[name] = float("inf")
            continue
        m = 0.0
        for k in range(n):
            vs = [s[k][2][i] for s in segs]
            if any(v is None for v in vs):
                continue
            m = max(m, max(vs) - min(vs))
        tol[name] = m
    return tol, n


def summary(rows, fields, every_s=5.0, fps=60.0, racer=0):
    """Race-relative samples every every_s seconds: time, player speed (mph), position, checkpoint, lap."""
    ix = col_index(fields)
    k0 = race_start(rows, ix)
    if k0 is None:
        return ["(no race in this trace)"]
    out = []
    f0 = rows[k0][0]
    step = None
    last_t = -1e9
    for f, ms, v in rows[k0:]:
        t = (f - f0) / fps
        if t - last_t < every_s:
            continue
        last_t = t
        p = [v[ix[f"r{racer}.pos.{c}"]] for c in "xyz"]
        sp = speed(v, ix, racer)
        ps = " ".join(f"{x:9.2f}" if x is not None else "        ?" for x in p)
        out.append(f"  t {t:5.1f}s frame {f:5d}  speed {sp if sp is not None else float('nan'):6.1f} mph  pos {ps}  "
                   f"cp {v[ix[f'r{racer}.cp']]} next {v[ix[f'r{racer}.nextcp']]} lap {v[ix[f'r{racer}.lap']]} "
                   f"progress {v[ix[f'r{racer}.progress']] if v[ix[f'r{racer}.progress']] is not None else float('nan'):.3f}")
    return out
