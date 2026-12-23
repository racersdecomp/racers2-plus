"""Screenshots of the harness (port.py shots, frames): the hook's BMP files, PNG, and how two pictures differ. Standard library only.

Pictures of the game are copyrighted: they stay in the build directories and are never committed."""
import struct
import zlib
from pathlib import Path

TOL = 40          # per-channel difference that counts as a differing pixel


# ---------------------------------------------------------------- images
class Img:
    """RGB image, rows top-down, 3 bytes per pixel."""

    def __init__(self, w, h, rows):
        self.w, self.h, self.rows = w, h, rows

    def px(self, x, y):
        r = self.rows[y]
        return r[x * 3], r[x * 3 + 1], r[x * 3 + 2]


def read_bmp(path):
    d = Path(path).read_bytes()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    bpp = struct.unpack_from("<H", d, 28)[0]
    if bpp != 24:
        raise ValueError(f"{path}: {bpp} bpp")
    stride = (w * 3 + 3) & ~3
    rows = []
    for y in range(abs(h)):
        sy = (abs(h) - 1 - y) if h > 0 else y
        src = d[off + sy * stride: off + sy * stride + w * 3]
        row = bytearray(w * 3)
        row[0::3], row[1::3], row[2::3] = src[2::3], src[1::3], src[0::3]
        rows.append(bytes(row))
    return Img(w, abs(h), rows)


def write_png(img, path):
    raw = b"".join(b"\0" + r for r in img.rows)

    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", img.w, img.h, 8, 2, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def read_png(path):
    """8-bit RGB / RGBA PNG, any filter."""
    d = Path(path).read_bytes()
    pos, idat, w = 8, b"", 0
    while pos < len(d):
        n, t = struct.unpack_from(">I4s", d, pos)
        body = d[pos + 8: pos + 8 + n]
        if t == b"IHDR":
            w, h, depth, ctype = struct.unpack_from(">IIBB", body)
            if depth != 8 or ctype not in (2, 6):
                raise ValueError(f"{path}: unsupported PNG")
            bpp = 3 if ctype == 2 else 4
        elif t == b"IDAT":
            idat += body
        pos += 12 + n
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1: (y + 1) * (stride + 1)])
        if f == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif f == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif f == 3:
            for i in range(stride):
                line[i] = (line[i] + ((line[i - bpp] if i >= bpp else 0) + prev[i]) // 2) & 255
        elif f == 4:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b, c = prev[i], prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        if bpp == 4:
            rgb = bytearray(w * 3)
            rgb[0::3], rgb[1::3], rgb[2::3] = line[0::4], line[1::4], line[2::4]
            rows.append(bytes(rgb))
        else:
            rows.append(bytes(line))
    return Img(w, h, rows)


def collect_shots(rd):
    """BMPs written by the DLL in run dir rd -> full-size PNGs (BMPs deleted). Returns the PNG paths."""
    out = []
    for b in sorted(Path(rd).glob("shot-*.bmp")):
        p = b.with_suffix(".png")
        try:
            write_png(read_bmp(b), p)
            b.unlink()
            out.append(str(p))
        except (OSError, ValueError, struct.error):
            out.append(str(b))
    return out


def shot_env(spec, rd):
    """Environment for the DLL's screenshot and draw-trace taps. spec: {"times": [s...], "every": s,
    "burst": "n:ms", "trace_at": [s...], "trace_frames": [n...], "trace_n": n}."""
    env = {}
    if spec.get("times") or spec.get("every"):
        env = {"LR2HOOK_SHOT_DIR": str(rd), "LR2HOOK_SHOTS": ",".join(f"{t:g}" for t in spec.get("times", ())),
               "LR2HOOK_SHOT_BURST": spec.get("burst") or "1:100"}
        if spec.get("every"):
            env["LR2HOOK_SHOT_EVERY"] = f"{spec['every']:g}"
    if spec.get("nomovies"):
        env["LR2HOOK_FASTSTART"] = "1"  # rt2: the movie player 0x499500 (orig + ours) returns at once
    if spec.get("scene_draws"):  # capture times count from the first frame with >= this many draw calls
        env["LR2HOOK_SCENE_DRAWS"] = str(spec["scene_draws"])
    if spec.get("trace_at") or spec.get("trace_frames"):
        env["LR2HOOK_TRACE_DIR"] = str(rd)
        env["LR2HOOK_TRACE_AT"] = ",".join(f"{t:g}" for t in spec.get("trace_at", ()))
        env["LR2HOOK_TRACE_FRAMES"] = ",".join(str(int(t)) for t in spec.get("trace_frames", ()))
        env["LR2HOOK_TRACE_N"] = str(spec.get("trace_n", 1))
    return env


def group_shots(paths):
    """[paths] -> {ms: [paths in burst order]} from shot-<ms>-<k>.png names."""
    g = {}
    for p in paths:
        stem = Path(p).stem.split("-")
        if len(stem) == 3 and p.endswith(".png"):
            g.setdefault(int(stem[1]), []).append((int(stem[2]), p))
    return {ms: [p for _, p in sorted(v)] for ms, v in g.items()}


def diffset(a, b, tol=TOL):
    """Indices y*w+x of pixels whose channels differ by more than tol (all pixels if the sizes differ)."""
    if (a.w, a.h) != (b.w, b.h):
        return set(range(max(a.w * a.h, b.w * b.h)))
    out = set()
    w = a.w
    for y in range(a.h):
        ra, rb = a.rows[y], b.rows[y]
        if ra == rb:
            continue
        base = y * w
        for x0 in range(0, w, 8):  # skip equal 8-pixel chunks (bytes compare in C)
            i0 = x0 * 3
            if ra[i0:i0 + 24] == rb[i0:i0 + 24]:
                continue
            for x in range(x0, min(x0 + 8, w)):
                i = x * 3
                if (abs(ra[i] - rb[i]) > tol or abs(ra[i + 1] - rb[i + 1]) > tol
                        or abs(ra[i + 2] - rb[i + 2]) > tol):
                    out.add(base + x)
    return out
