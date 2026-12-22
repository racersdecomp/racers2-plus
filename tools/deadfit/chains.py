"""chains.py: PS2 evidence for the place of the stand-ins (op310).
The PS2 map's unreferenced list is in source order inside a file (110 neighbouring pairs with a PC address agree, 5 do not; live
functions 2458 / 129). It holds the stand-ins and also dead PS2 functions that have a PC body: anchors with a known original address.
The list has two orders, plain symbols and .mwcats_ records (they differ in 12 of 200 files, same agreement with PC): only what
BOTH say is used.
  constraints() -> bound {(name, object): (lowest, highest original address)}, before {((name, object), (name, object))},
                   order [(name, object)] (a linear order that satisfies `before`)"""
import sys, re, collections, pickle
sys.path.insert(0, 'tools'); sys.path.insert(0, 'tools/ps2'); sys.path.insert(0, 'build/deadfit')
import unref, place
import layoutscore as LS
INF = 1 << 32


def cm(d):
    p = re.sub(r'\(.*$', '', d).split('::')
    return '::'.join(p[-2:]) if len(p) > 1 else None


def pcnames():
    w = pickle.load(open('build/scratch_win.pkl', 'rb')); r2o = {r: o for o, r in w['pair'].items()}
    pc = collections.defaultdict(set)
    for a, l in w['ourf'].items():
        if len(l) != 1 or a not in r2o: continue
        s, o = l[0]
        m = re.match(r'\?(\w+)@(\w+)@@', s)
        if m: pc[m[2] + '::' + m[1]].add((r2o[a], o))
        m = re.match(r'\?\?([01])(\w+)@@', s)
        if m: pc[m[2] + '::' + ('~' if m[1] == '1' else '') + m[2]].add((r2o[a], o))
    return pc


def lists():
    """file -> (names in plain order, names in .mwcats_ order), dead functions only"""
    L = open(unref.MAP, encoding='latin-1').read().split('\n')
    a = next(i for i, l in enumerate(L) if l.startswith('# Unreferenced symbols')); ent = []
    for l in L[a + 1:]:
        if l.startswith('#'): break
        m = re.match(r'\s+(\S.*?)\t\((.*?)\s*\)\s*$', l)
        if m: ent.append((m[1], m[2]))
    dead = {e for e in ent if not e[0].startswith('.mwcats_')}; cats = {(s[8:], f) for s, f in ent if s.startswith('.mwcats_')}
    P = collections.defaultdict(list); M = collections.defaultdict(list)
    for s, f in ent:
        if s.startswith('.mwcats_'):
            if (s[8:], f) in dead: M[f].append(s[8:])
        elif (s, f) in cats: P[f].append(s)
    return {f: (P[f], M[f]) for f in P}


def constraints():
    pc = pcnames(); names = collections.defaultdict(set)
    for b in place.blocks(): names[b['name'].split('(')[0]].add(b['file'][4:] + '.obj')
    bound = {}; before = set(); order = []
    for f, (P, M) in lists().items():
        cp = [cm(unref.demangle(s)) for s in P]; cnt = collections.Counter(cp)
        ip = {s: i for i, s in enumerate(P)}; im = {s: i for i, s in enumerate(M)}; nm = dict(zip(P, cp))
        lt = lambda x, y: ip[x] < ip[y] and im[x] < im[y]
        si = [s for s in M if nm[s] in names]
        for obj in sorted({o for s in si for o in names[nm[s]]}):
            anch = [(s, next(iter(pc[nm[s]]))[0]) for s in M if nm[s] in pc and cnt[nm[s]] == 1 and len(pc[nm[s]]) == 1 and next(iter(pc[nm[s]]))[1] == obj]
            anch = [anch[j] for j in LS.lis_keep([a for s, a in anch])]
            mine = [s for s in si if obj in names[nm[s]] and (nm[s], obj) not in bound]
            for s in mine:
                bound[(nm[s], obj)] = (max([a for t, a in anch if lt(t, s)], default=0), min([a for t, a in anch if lt(s, t)], default=INF))
                order.append((nm[s], obj))
            before |= {((nm[s], obj), (nm[t], obj)) for s in mine for t in mine if lt(s, t)}
    return bound, before, order


def check(pl, blocks):
    """places (name -> anchor text) against the constraints: (outside the bounds, pairs in the wrong order, pairs)"""
    bound, before, order = constraints(); at = {}
    for b in blocks:
        p = pl.get(b['name'], b['anchor']); at[(b['name'].split('(')[0], b['file'][4:] + '.obj')] = INF if p == 'END' else int(p, 16)
    out = [k for k, (lo, hi) in bound.items() if not lo < at[k] <= hi]
    return out, [(x[0], y[0]) for x, y in before if at[x] > at[y]], len(before)


if __name__ == '__main__':
    import json
    bound, before, order = constraints()
    o, w, n = check(json.load(open('build/deadfit/place.json')), place.blocks())
    print('stand-ins on the list', len(bound), 'with a bound', sum(v != (0, INF) for v in bound.values()), 'with a bound or an order',
          len({k for k, v in bound.items() if v != (0, INF)} | {x for p in before for x in p}))
    print('outside their bounds', len(o), '; pairs in the wrong order', len(w), 'of', n)
