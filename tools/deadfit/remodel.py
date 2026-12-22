"""remodel.py POP.pkl FIT.out OUT.out NEWPOP.pkl: bring the model in line with the population of the landed build.

Two things the model cannot know before the bodies are written (op320, MEASURED with popcmp.py):
  - a function at the end of the source stands in FRONT of the unit's adjustor thunks (`@@W`), which cl writes last (layout rule C6);
  - an inline member that is emitted at its first caller moves when that caller becomes filler.
Rewrites realx.txt and realx.txt.names (the old ones are kept as *.bak) and carries FIT over to OUT."""
import difflib
import json
import os
import pickle
import re
import shutil
import sys

sys.path.insert(0, 'tools/attic')
sys.path.insert(0, 'tools')
import icfsurv as I   # noqa: E402
I.CRT = 'old'
S = 'build/deadfit/'


def nn(s):
    m = re.match(r'\?(\w+)@(\w+)@@', s)
    return m[2] + '::' + m[1] if m else s


def objn(t):
    m = re.search(r'\(([^)]+)\)', t)
    return os.path.basename(m[1] if m else t)


pop = pickle.load(open(sys.argv[1], 'rb'))
names = json.load(open(S + 'realx.txt.names'))
dead = {(n[0], n[1]) for n in names}
R = I.analyze(os.path.abspath('build'), os.path.abspath('build/icfsurv_old'))
new = [(x[0][0], objn(x[0][1]), x[1] * 100000 + x[2]) for x in R['items']]
new = [x for x in new if (nn(x[0]), x[1]) not in dead]
assert len(new) == len(pop), (len(new), len(pop))
mp = {}
used = [False] * len(new)
free = []
for t, i, j, x, y in difflib.SequenceMatcher(None, pop, new, autojunk=False).get_opcodes():
    if t == 'equal':
        for d in range(j - i):
            mp[i + d] = x + d
            used[x + d] = True
    else:
        free += range(i, j)
for i in free:
    j = next((j for j, v in enumerate(new) if v == pop[i] and not used[j]), None)
    if j is None:       # the live function itself changed (op322): same name and object, new size or relocation count
        j = next((j for j, v in enumerate(new) if v[:2] == pop[i][:2] and not used[j]), None)
        if j is None:
            sys.exit('live item gone: %s %s' % pop[i][:2])
        print('key', pop[i][2], '->', new[j][2], pop[i][0][:60])
    mp[i], used[j] = j, True
    print('moved', pop[i][0][:60], i, '->', j)
end = {}
for j, v in enumerate(new):
    if not (re.search(r'@@W\w*@', v[0]) and v[0].startswith('?')):
        end[v[1]] = j + 1
L = open(S + 'realx.txt').read().split('\n')
N, G, C = map(int, L[0].split())
key = L[1].split()
nk = [None] * N
for i in range(N):
    nk[mp[i]] = str(new[mp[i]][2])
L[1] = ' '.join(nk)
for g in range(2, 2 + G):
    v = L[g].split()
    for k in range(2, len(v), 3):
        v[k] = str(mp[int(v[k])])
    L[g] = ' '.join(v)
place, changed = [], 0
for c in range(C):
    v = L[2 + G + c].split()
    old = list(map(int, v[3:]))
    p = [end[names[c][1]] if lab == 'END' else mp[q] for lab, q in zip(names[c][2], old)]
    changed += sum(lab == 'END' and q < N and mp.get(q - 1, -9) + 1 != r for lab, q, r in zip(names[c][2], old, p))
    place.append(dict(zip(old, p)))
    names[c][3] = p
    L[2 + G + c] = ' '.join(v[:3] + [str(x) for x in p])
for f in ('realx.txt', 'realx.txt.names'):
    shutil.copyfile(S + f, S + f + '.bak')
open(S + 'realx.txt', 'w').write('\n'.join(L))
json.dump(names, open(S + 'realx.txt.names', 'w'))
o = ['# wrong 99: remodelled']
for l in open(sys.argv[2]).read().split('\n')[1:]:
    if l.strip():
        i, p, z, r = l.split()
        o.append('%s %d %s %s' % (i, place[int(i)][int(p)], z, r))
open(sys.argv[3], 'w').write('\n'.join(o) + '\n')
pickle.dump(new, open(sys.argv[4], 'wb'))
print('END places corrected', changed)
