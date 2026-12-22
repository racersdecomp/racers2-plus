"""tight.py: narrow the fold windows of realx.txt (op323, op324; layout rule DF-27)

1. Address order: survivors stand in link order, so a member that cannot lie between the neighbouring groups' survivors goes.
2. The d3dx8 groups have no paired neighbours in prep.py. Kept library functions beside them give the windows: 0x526ce3 must stand
   behind BltBox2D_X4R4G4B4, 0x52b763 and 0x52b768 behind CD3DXCodecDXT::Decode (0x52b6ef). LIB = members to drop from the front.
fast.c also demands the order of three neighbouring pairs (52b763 < 52b768, 52be86 < 52be8b, 52be65 < 52be81)."""
LIB = {0x526ce3: 1, 0x52b763: 2, 0x52b768: 2}
F = 'build/deadfit/realx.txt'
L = open(F).read().split('\n')
N, G, C = map(int, L[0].split())
g = []
for i in range(2, 2 + G):
    v = list(map(int, L[i].split()))
    m = sorted(tuple(v[2 + 3 * j:5 + 3 * j]) for j in range(v[1]))
    k = LIB.get(v[0])
    g.append((v[0], i, m if k is None else [(a, int(n >= k), x) for n, (a, w, x) in enumerate(m)]))
g.sort()
fit, lo = [], -1
for o, _, m in g:
    c = [a for a, w, _ in m if w and a > lo]
    fit.append(c or [a for a, w, _ in m if w])
    if c:
        lo = min(c)
hi = 1 << 30
for j in range(G - 1, -1, -1):
    c = [a for a in fit[j] if a < hi]
    if c:
        fit[j], hi = c, max(c)
n = 0
for (o, i, m), f in zip(g, fit):
    new = '%d %d ' % (o, len(m)) + ' '.join('%d %d %d' % (a, a in f, x) for a, _, x in m)
    n += sum(map(int, L[i].split()[3::3])) != len(f)
    L[i] = new
open(F, 'w').write('\n'.join(L))
print('windows tightened', n)
