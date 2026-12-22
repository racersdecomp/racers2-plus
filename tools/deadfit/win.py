"""win.py LO HI [build]: original functions LO..HI with our paired address, delta, our object and every name at our address"""
import sys, os, pickle
sys.path.insert(0, 'tools')
import equiv, layoutscore as L
lo, hi = int(sys.argv[1], 16), int(sys.argv[2], 16)
bd = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'build')
cache = bd + '/scratch_win.pkl'
key = os.path.getmtime(bd + '/LEGORacers2.map')
d = None
if os.path.exists(cache):
    d = pickle.load(open(cache, 'rb'))
    if d['key'] != key:
        d = None
if d is None:
    m = equiv.Model(bd)
    pair = dict(m.o2r)
    for o_, (r_, _s) in m.label_pairs.items():
        pair.setdefault(o_, r_)
    syms = L.parse_map(bd + '/LEGORacers2.map')
    ourf = {}
    for a, n, o, f, s in syms:
        if s == 1:
            ourf.setdefault(a, []).append((n, o.lower()))   # the population has lower-case object names
    import progress_common as pc
    d = {'key': key, 'pair': pair, 'ourf': ourf, 'allf': sorted(pc.all_functions())}
    pickle.dump(d, open(cache, 'wb'))
pair, ourf = d['pair'], d['ourf']
for o in d['allf']:
    if not lo <= o < hi:
        continue
    r = pair.get(o)
    if r is None:
        print('%06x  --------  unpaired' % o)
        continue
    names = ourf.get(r, [])
    print('%06x  %06x %+7d  %-28s %s%s' % (o, r, r - o, names[0][1] if names else '?',
                                         names[0][0][:90] if names else '?', '  (+%d)' % (len(names) - 1) if len(names) > 1 else ''))
