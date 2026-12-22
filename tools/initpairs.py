"""Pair compiler-generated functions that have no source line (installed after tools/staticpairs.py by the same
hook).

What: the dynamic initialisers of global objects and the functions the compiler hangs on them. Per unit the original
has (a) a table entry (`call init ; jmp registrar`, 10 bytes) that the CRT calls, (b) `init` (constructs the object),
(c) `registrar` (`push teardown ; call atexit ; pop ecx ; ret`) and (d) `teardown` (destroys the object). Entries that
need no registrar point straight at the initialiser. They are reached only from the CRT initialiser table, so no
annotation can name them; ours carry the PDB name `$E<n>` (one name in many units), so reccmp cannot pair them by name.
Also: scalar/vector deleting destructors and adjustor thunks, whose PDB names (`??_G...`) have no original partner
unless the class is annotated by hand.
How: candidates of both sides that are still unmatched are reduced to a shape key (mnemonics, operand shapes, small
immediates; addresses, branch targets masked) and aligned in address order (difflib). A pair is kept when the shapes
are equal and its position agrees with the neighbouring already-matched functions (so a unit we have not written can
not donate its initialisers to the next unit). Pairs become ordinary matched functions, scored by reccmp itself.
The pairs are derived on every run. The one committed input is tools/initpairs_sizes.csv (address and size of the
original functions): a function missing from it is not paired. LR2_NOINITPAIRS=1 turns it off, LR2_INITPAIRS_VERBOSE=1 logs.
"""
import bisect
import csv
import difflib
import os
import re
import struct
import sys

GAME_END = 0x519E90
FUZZY_MIN = 0.5     # shape similarity floor of the near-miss pass (LR2_INITPAIRS_EXACT=1: exact shapes only)
DELETING = re.compile(rb'\xf6\x44\x24\x08\x01\x74.\x56\xe8....\x83\xc4\x04', re.S)
ADJUSTOR = re.compile(rb'^(\x83[\xe9\xc1].|\x81[\xe9\xc1]....|\x8b\x4c\x24\x04(\x83[\xe9\xc1].|\x81[\xe9\xc1]....)\x89\x4c\x24\x04)\xe9....$',
                      re.S)


def _log(msg):
    if os.environ.get('LR2_INITPAIRS_VERBOSE'):
        sys.stderr.write('initpairs: %s\n' % msg)


def _orig_sizes():
    """{address: size} of the original functions that can be paired here (tools/initpairs_sizes.csv)"""
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'initpairs_sizes.csv')
    with open(p, newline='') as fh:
        return {int(r['address'], 16): int(r['size']) for r in csv.DictReader(fh)}


def _map_objs(binpath):
    """[(address, object file)] of the function symbols in the map next to our binary (same stem), sorted; [] if none"""
    if not binpath:
        return []
    p = os.path.splitext(str(binpath))[0] + '.map'
    if not os.path.exists(p):
        return []
    out = []
    for ln in open(p, errors='replace'):
        f = ln.split()
        if len(f) >= 4 and ':' in f[0] and len(f[2]) == 8 and f[3] == 'f':
            try:
                out.append((int(f[2], 16), f[-1]))
            except ValueError:
                pass
    return sorted(out)


def orig_groups(orig_bin, sizes):
    """-> {'init': set(addr), 'dtor': set(addr), 'adjustor': set(addr)} of original functions by byte pattern"""
    code = {}
    for r in orig_bin.get_code_regions():
        code[r.range.start] = orig_bin.read(r.range.start, len(r.range))
    base0 = min(code)
    text = code[base0]
    texts = (base0, text)

    def rd(a, n):
        o = a - texts[0]
        return text[o:o + n] if 0 <= o < len(text) else b''

    ents = set()
    for m in re.finditer(rb'\x68(....)\x68(....)\xe8', text, re.S):
        end, beg = struct.unpack('<II', m.group(1) + m.group(2))
        if 0x530000 <= beg < end <= 0x700000 and (end - beg) % 4 == 0 and end - beg >= 16:
            for a in range(beg, end, 4):
                try:
                    v = struct.unpack('<I', orig_bin.read(a, 4))[0]
                except Exception:
                    continue
                if 0x401000 <= v < GAME_END:
                    ents.add(v)
    init = set()
    for v in ents:
        b = rd(v, 10)
        if len(b) == 10 and b[0] == 0xe8 and b[5] == 0xe9:       # per-unit wrapper: call init ; jmp registrar
            ini = (v + 5 + struct.unpack('<i', b[1:5])[0]) & 0xffffffff
            reg = (v + 10 + struct.unpack('<i', b[6:10])[0]) & 0xffffffff
            init.update((v, ini, reg))
            r = rd(reg, 12)
            if len(r) == 12 and r[0] == 0x68 and r[5] == 0xe8 and r[10:12] == b'\x59\xc3':
                td = struct.unpack('<I', r[1:5])[0]
                if td in sizes:
                    init.add(td)
        else:
            t = v
            if b[:1] == b'\xe9':                                 # incremental-link thunk -> the real initialiser
                t = (v + 5 + struct.unpack('<i', b[1:5])[0]) & 0xffffffff
            init.add(t)
    dtor, adj = set(), set()
    for a, n in sizes.items():
        b = rd(a, n)
        if n <= 14 and ADJUSTOR.match(b):
            adj.add(a)
        elif 20 <= n <= 80 and DELETING.search(b) and b'\xc2\x04\x00' in b[-6:]:
            dtor.add(a)
    init = {a for a in init if a in sizes}
    return {'init': init, 'dtor': dtor - init, 'adjustor': adj - init}


def run(cmp, decode):
    """cmp: finished Compare; decode(binf, img, addr, size) -> [(key, addrs)] as in staticpairs.run"""
    from reccmp.types import EntityType, ImageId

    db = cmp._db
    sizes = _orig_sizes()
    groups = orig_groups(cmp.orig_bin, sizes)
    _log('orig candidates: %s' % {k: len(v) for k, v in groups.items()})

    def func_key(binf, img, addr, size):
        ins = decode(binf, img, addr, size)
        return tuple(k for k, _ in ins)

    # anchors: matched function pairs (orig, recomp) used to check the position of a candidate pair
    anchors = sorted((m.recomp_addr, m.orig_addr) for m in db.get_functions()
                     if m.recomp_addr and m.orig_addr and 0x401000 <= m.orig_addr < GAME_END)
    all_anchors = list(anchors)
    # keep the longest chain that is increasing in both images: a function placed differently by the link (or a
    # wrongly paired one) must not make the window of its neighbours empty
    tails, idx, prev = [], [], [-1] * len(anchors)
    for i, (_, oa) in enumerate(anchors):
        k = bisect.bisect_left([anchors[t][1] for t in tails], oa)
        if k == len(tails):
            tails.append(i)
        else:
            tails[k] = i
        prev[i] = tails[k - 1] if k else -1
    chain, i = [], tails[-1] if tails else -1
    while i >= 0:
        chain.append(i)
        i = prev[i]
    anchors = [anchors[i] for i in reversed(chain)]
    a_rec = [a for a, _ in anchors]
    _log('anchors %d, orig-order inversions %d' % (len(anchors), sum(1 for i in range(1, len(anchors)) if anchors[i][1] < anchors[i - 1][1])))

    def window(r):
        i = bisect.bisect_left(a_rec, r)
        lo = anchors[i - 1][1] if i > 0 else 0x401000
        hi = anchors[i][1] if i < len(anchors) else GAME_END
        return lo, hi

    recomp = []
    for e in db.unmatched(ImageId.RECOMP):
        if e.entity_type != EntityType.FUNCTION:
            continue
        a = e.recomp_addr
        sz = e.any_size(ImageId.RECOMP)
        if a is None or not sz or sz > 16384:
            continue
        nm = e.get('symbol') or e.name or ''
        recomp.append((a, sz, nm))
    recomp.sort()
    _log('unmatched recomp functions: %d' % len(recomp))
    if os.environ.get('LR2_INITPAIRS_DUMP'):
        with open(os.environ['LR2_INITPAIRS_DUMP'], 'w') as f:
            for a, sz, nm in recomp:
                f.write('%x %d %s\n' % (a, sz, nm))

    orig_all = set()
    for g in groups.values():
        orig_all |= g
    ometa = {}
    for a in sorted(orig_all):
        eo = db.get(ImageId.ORIG, a, exact=True)
        if eo is not None and eo.matched:
            continue
        ometa[a] = func_key(cmp.orig_bin, ImageId.ORIG, a, sizes[a])
    rmeta = [(a, sz, nm, func_key(cmp.recomp_bin, ImageId.RECOMP, a, sz)) for a, sz, nm in recomp]
    ol = sorted(ometa)
    rmeta = [m for m in rmeta if m[3] != (('jmp', 'T'),)]       # incremental-link thunks: not functions of ours
    rl = [m[0] for m in rmeta]
    pairs = []
    fuzzy = []
    used_o, used_r = set(), set()
    # adjustor thunks first, by TARGET (ns3): `sub ecx, N ; jmp F` pairs with ours of the same prefix jumping to our
    # partner of F. Shape order alone pairs the wrong one when a gap holds two thunks of one adjustment (0x486a80).
    def adj_parts(binf, a, n):
        try:
            b = binf.read(a, n)
        except Exception:
            return None
        for k in range(min(n, 14), 4, -1):
            if ADJUSTOR.match(b[:k]):
                return b[:k - 5], (a + k + struct.unpack('<i', b[k - 4:k])[0]) & 0xffffffff
        return None
    rby = {}
    for a, sz, nm, key in rmeta:
        if len(key) <= 4 and sz <= 16:
            p = adj_parts(cmp.recomp_bin, a, sz)
            if p:
                rby.setdefault((p[0], p[1]), []).append((a, sz, nm))
    nadj = 0
    for o in sorted(groups.get('adjustor', ())):
        if o not in ometa:
            continue
        p = adj_parts(cmp.orig_bin, o, sizes[o])
        if not p:
            continue
        t = db.get(ImageId.ORIG, p[1], exact=True)
        if t is None or not t.matched or not t.recomp_addr:
            continue
        for r, rsz, nm in rby.get((p[0], t.recomp_addr), ()):
            if r not in used_r:
                used_o.add(o)
                used_r.add(r)
                pairs.append((o, r, rsz, nm))
                nadj += 1
                break
    _log('adjustors paired by target: %d' % nadj)
    skipped = 0
    # per gap between two consecutive matched functions: align that gap's candidates only (a unit of ours that the
    # original lacks, or the reverse, can then not shift the pairing of another unit)
    bounds = [(0, 0x401000, 0, GAME_END * 2)]
    for i in range(len(anchors) + 1):
        rlo = a_rec[i - 1] if i > 0 else 0
        rhi = a_rec[i] if i < len(anchors) else 1 << 32
        olo = anchors[i - 1][1] if i > 0 else 0x401000
        ohi = anchors[i][1] if i < len(anchors) else GAME_END
        if olo >= ohi:
            skipped += 1
            continue
        j1, j2 = bisect.bisect_right(rl, rlo), bisect.bisect_left(rl, rhi)
        i1, i2 = bisect.bisect_right(ol, olo), bisect.bisect_left(ol, ohi)
        if j1 >= j2 or i1 >= i2:
            continue
        ok = [ometa[a] for a in ol[i1:i2]]
        rk = [rmeta[j][3] for j in range(j1, j2)]
        sm = difflib.SequenceMatcher(None, ok, rk, autojunk=False)
        if os.environ.get('LR2_INITPAIRS_GAPS'):
            _log('gap orig %x..%x [%s] ours %x..%x [%s] ops %s' % (
                olo, ohi, ' '.join('%x:%d' % (a, len(ometa[a])) for a in ol[i1:i2]), rlo, rhi,
                ' '.join('%x:%d' % (rmeta[j][0], len(rmeta[j][3])) for j in range(j1, j2)),
                [(t, x1, x2, y1, y2) for t, x1, x2, y1, y2 in sm.get_opcodes() if t != 'equal']))
        for tag, a1, a2, b1, b2 in sm.get_opcodes():
            if tag == 'replace' and not os.environ.get('LR2_INITPAIRS_EXACT'):
                # near-miss fallback (ns3): an initialiser whose code differs a little (register choice, inline cut)
                # has no equal shape; pair it in order, 1:1, with the first remaining candidate of this replaced run
                # whose shape is similar enough. reccmp then scores it like any function (below 100% when it differs).
                nxt = b1
                for a in range(a1, a2):
                    o = ol[i1 + a]
                    if o in used_o or len(ok[a]) < 8:
                        continue
                    for b in range(nxt, b2):
                        r, rsz, nm, rkey = rmeta[j1 + b]
                        if r in used_r or not (0.5 <= len(rkey) / float(len(ok[a])) <= 2.0):
                            continue
                        if difflib.SequenceMatcher(None, ok[a], rkey, autojunk=False).ratio() < FUZZY_MIN:
                            continue
                        used_o.add(o)
                        used_r.add(r)
                        pairs.append((o, r, rsz, nm))
                        fuzzy.append((o, r))
                        nxt = b + 1
                        break
                continue
            if tag != 'equal':
                continue
            for d in range(a2 - a1):
                o = ol[i1 + a1 + d]
                r, rsz, nm, _ = rmeta[j1 + b1 + d]
                if o in used_o or r in used_r:
                    continue
                used_o.add(o)
                used_r.add(r)
                pairs.append((o, r, rsz, nm))
    _log('near-miss pairs (shape ratio >= %.2f): %d' % (FUZZY_MIN, len(fuzzy)))
    # (tools19) Unit check where our link order is not the original's. The chain above keeps only the longest run of
    # anchors increasing in both images. In the exe (link order = the original's) that is most anchors (4187 of
    # 4735) and a chain gap is a unit or two; the hook DLL links src/*.cpp in name order, the chain keeps 901 of 4735,
    # a gap spans many units, and the identical-shaped per-unit maths.h initialiser `fld [pi]; fadd st,st; fstp
    # [twopi]; ret` paired with ANOTHER unit's: physglobals.cpp's $E1 (original 0x4f8e10) with checkpoint.cpp's
    # 0x4bcda0, so staticpairs named that copy of 2 pi after 0x67a1c8 and hook_gen redirected the DLL's physglobals
    # initialiser into checkpoint's g_twoPi (132 of 231 DLL pairs were another unit's). So, when the chain holds
    # under half of the anchors: take the matched function P right before our candidate and N right after it (any
    # anchor), each only if it is in our candidate's own object file (map next to our binary, same stem); the
    # original must lie in the original gap after P's original or before N's (up to the next matched original).
    # Else the pair is dropped: the initialiser's statics stay DLL-local (right for the harness), where a wrong pair
    # writes another unit's. Adjustor thunks are paired by target above and are exempt. LR2_INITPAIRS_NOUNITCHECK=1
    # turns it off. The exe's pairing is unchanged (the check is off there).
    strict = len(anchors) < 0.5 * len(all_anchors)
    _log('chain %d of %d anchors: unit check %s' % (len(anchors), len(all_anchors), 'on' if strict else 'off'))
    objs = _map_objs(getattr(cmp.recomp_bin, 'filepath', None)) if strict else []
    if strict and objs and not os.environ.get('LR2_INITPAIRS_NOUNITCHECK'):
        obj_starts = [a for a, _ in objs]

        def obj_of(a):
            j = bisect.bisect_right(obj_starts, a) - 1
            return objs[j][1] if j >= 0 else None
        aa_rec = [a for a, _ in all_anchors]
        o_sorted = sorted(o for _, o in all_anchors)
        kept, ndrop = [], 0
        adjs = groups.get('adjustor', ())
        for p in pairs:
            o, r = p[0], p[1]
            ob = obj_of(r)
            i = bisect.bisect_left(aa_rec, r)
            ok_ = o in adjs
            if not ok_ and i > 0 and obj_of(all_anchors[i - 1][0]) == ob:
                x = all_anchors[i - 1][1]
                j = bisect.bisect_right(o_sorted, x)
                ok_ = x < o < (o_sorted[j] if j < len(o_sorted) else GAME_END)
            if not ok_ and i < len(all_anchors) and obj_of(all_anchors[i][0]) == ob:
                x = all_anchors[i][1]
                j = bisect.bisect_left(o_sorted, x)
                ok_ = (o_sorted[j - 1] if j > 0 else 0x401000) < o < x
            if ok_:
                kept.append(p)
            else:
                ndrop += 1
                _log('dropped %x = %x (%s): original not next to a matched neighbour of the same unit' % (o, r, ob))
        pairs = kept
        _log('dropped by the unit check: %d' % ndrop)
    off = skipped

    _log('aligned %d, gaps skipped (anchor inversion) %d' % (len(pairs), off))
    kinds = {}
    if os.environ.get('LR2_INITPAIRS_UNPAIRED'):
        kk = {a: k for k, g in groups.items() for a in g}
        with open(os.environ['LR2_INITPAIRS_UNPAIRED'], 'w') as f:
            for a in ol:
                if a not in used_o:
                    f.write('%x %d %s' % (a, sizes[a], kk[a]) + chr(10))
    for k, g in groups.items():
        for a in g:
            kinds[a] = k
    stat = {}
    with db.batch() as batch:
        for o, r, rsz, nm in pairs:
            name = 'ip_%s_%x' % (kinds.get(o, 'gen'), o)
            batch.set(ImageId.ORIG, o, name=name, type=EntityType.FUNCTION, size=sizes[o])
            batch.set(ImageId.RECOMP, r, name=name, type=EntityType.FUNCTION, size=rsz)
            batch.match(o, r)
            stat[kinds.get(o, 'gen')] = stat.get(kinds.get(o, 'gen'), 0) + 1
    if pairs:
        _log('first pair name seen from orig: %r, recomp: %r' % (db.get(ImageId.ORIG, pairs[0][0], exact=True).name, db.get(ImageId.RECOMP, pairs[0][1], exact=True).name))
    _log('paired %s of %s candidates' % (stat, {k: len(v) for k, v in groups.items()}))
