#!/usr/bin/env python3
"""What the game asks of Direct3D 8 at run time (PORTING.md "Graphics").

  python -I tools/gfx_inventory.py run [SCENARIO ...]   run the ORIGINAL exe on the logging null device (default: all of
                                                        tools/rt.py), one file per scenario in build-port-x87/inventory/
  python -I tools/gfx_inventory.py report [PREFIX ...]  merge those files; print each key with its total count and the
                                                        scenarios that have it, enum values by name
  python -I tools/gfx_inventory.py counts               distinct pipeline / shader combinations, per-frame maxima

Needs `tools/port.py --x87 build` (the harness DLL and launcher). The output holds no game data and is not committed."""
import argparse
import concurrent.futures
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port  # noqa: E402

OUT = ROOT / "build-port-x87" / "inventory"


def run(scenarios):
    port.use_build(True)
    a = argparse.Namespace(frames=None, every=1, real_display=False, fresh=False, draws=False, sound=False)
    rt = port.harness(a)
    OUT.mkdir(parents=True, exist_ok=True)
    runs = []
    for s in scenarios or list(rt.SCENARIOS):
        r = port.Run(rt, s, False, a)  # edits os.environ: one by one
        r.key += "-inventory"
        (OUT / f"{s}.txt").unlink(missing_ok=True)
        r.env["LR2HOOK_INVENTORY"] = str(OUT / f"{s}.txt")
        runs.append(r)

    def one(r):
        r.start()
        rows = list(r.rows())
        res = r.finish(stop=r.hung)
        print(f"{r.scenario}: {res['outcome']}{' HUNG' if r.hung else ''}, frame {rows[-1][0] if rows else '-'} of {r.frames},"
              f" game modes {' '.join(map(str, port.reached(rows)))}", flush=True)

    with concurrent.futures.ThreadPoolExecutor(4) as ex:
        list(ex.map(one, runs))
    return 0


def load():
    """{key: [total count, set of scenarios]}, {scenario: {frames, maxdraws, maxverts}}"""
    keys, stats = {}, {}
    for f in sorted(OUT.glob("*.txt")):
        for line in f.read_text().splitlines():
            n, key = line.split(" ", 1)
            if key in ("frames", "maxdraws", "maxverts"):
                stats.setdefault(f.stem, {})[key] = int(n)
                continue
            e = keys.setdefault(key, [0, set()])
            e[0] += int(n)
            e[1].add(f.stem)
    return keys, stats


def enums():
    """{enum name: {value: member without the prefix}} from the DirectX 8 SDK header."""
    text = (Path(port.config()["shared"]) / "tools/dx8sdk/include/d3d8types.h").read_text(errors="replace")
    out = {}
    for name, prefix in (("D3DRENDERSTATETYPE", "D3DRS_"), ("D3DTEXTURESTAGESTATETYPE", "D3DTSS_"), ("D3DFORMAT", "D3DFMT_"),
                         ("D3DTEXTUREOP", "D3DTOP_"), ("D3DPRIMITIVETYPE", "D3DPT_"), ("D3DTRANSFORMSTATETYPE", "D3DTS_")):
        body = re.search(r"typedef enum _%s\s*\{(.*?)\}" % name, text, re.S)[1]
        body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
        vals, v = {}, -1
        for m in re.finditer(r"(%s\w+)\s*(?:=\s*(MAKEFOURCC\s*\([^)]*\)|[^,\n]+))?" % prefix, body):
            expr = (m[2] or "").strip()
            if expr.startswith("MAKEFOURCC"):
                v = sum(ord(c) << 8 * i for i, c in enumerate(re.findall(r"'(.)'", expr)))
            elif re.fullmatch(r"0x[0-9a-fA-F]+|\d+", expr):
                v = int(expr, 0)
            else:
                v += 1
            vals.setdefault(v, m[1][len(prefix):])
        out[name] = vals
    return out


def decode(key, e):
    rs, tss, fmt = e["D3DRENDERSTATETYPE"], e["D3DTEXTURESTAGESTATETYPE"], e["D3DFORMAT"]
    w = key.split()
    if w[0] in ("rs.set", "rs.draw"):
        w[1] = rs.get(int(w[1]), w[1])
    elif w[0] in ("tss.set", "tss.draw"):
        t = int(w[2])
        w[2] = tss.get(t, w[2])
        if w[2] in ("COLOROP", "ALPHAOP") and w[3] != "many":
            w[3] = e["D3DTEXTUREOP"].get(int(w[3], 16), w[3])
    elif w[0] == "transform.set":
        w[1] = e["D3DTRANSFORMSTATETYPE"].get(int(w[1]), w[1])
    return re.sub(r"\bfmt=(\d+)", lambda m: "fmt=" + fmt.get(int(m[1]), m[1]), " ".join(w))


def report(prefixes):
    keys, _ = load()
    e = enums()
    total = len(list(OUT.glob("*.txt")))
    for key in sorted(keys, key=lambda k: [int(x) if x.isdigit() else x for x in re.split(r"(\d+)", k)]):
        if prefixes and not any(key.startswith(p) for p in prefixes):
            continue
        if not prefixes and key.startswith(("pipeline ", "shader ")):
            continue
        n, s = keys[key]
        where = "all" if len(s) == total else " ".join(sorted(s)) if len(s) <= 4 else f"{len(s)}/{total}"
        print(f"{decode(key, e)}  | {n} | {where}")
    return 0


def counts():
    keys, stats = load()
    for kind in ("pipeline", "shader"):
        k = [x for x in keys if x.startswith(kind + " ")]
        print(f"{len(k)} distinct {kind} keys")
    k = [x.split(" ", 1)[1] for x in keys if x.startswith("pipeline ")]
    print(f"{len({re.sub(r' layout=.*', '', x) for x in k})} distinct fixed GPU states (without the vertex layout)")
    print(f"{len(stats)} scenarios, {sum(s.get('frames', 0) for s in stats.values())} frames;"
          f" most draws in a frame {max(s['maxdraws'] for s in stats.values())},"
          f" most vertices {max(s['maxverts'] for s in stats.values())}")
    for name, s in sorted(stats.items()):
        print(f"  {name}: {s['frames']} frames, max {s['maxdraws']} draws, {s['maxverts']} vertices")
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("cmd", choices=("run", "report", "counts"))
    p.add_argument("args", nargs="*")
    a = p.parse_args()
    return run(a.args) if a.cmd == "run" else report(a.args) if a.cmd == "report" else counts()


if __name__ == "__main__":
    sys.exit(main())
