"""popcmp.py POP.pkl FIT.out: the population a fit predicts against the one in the built objects, item by item in link order.
POP.pkl: [(symbol, object, key)] of the live items the fit was made on (index = the index in realx.txt)."""
import collections
import difflib
import json
import os
import pickle
import re
import sys

sys.path.insert(0, 'tools/attic')
sys.path.insert(0, 'tools')
import icfsurv as I   # noqa: E402
I.CRT = 'old'
S = 'build/deadfit/'


def nn(s):
    m = re.match(r'\?(\w+)@(\w+)@@', s)
    return m[2] + '::' + m[1] if m else s


M = pickle.load(open(sys.argv[1], 'rb'))
nm = json.load(open(S + 'realx.txt.names'))
at = collections.defaultdict(list)
for l in open(sys.argv[2]).read().split('\n')[1:]:
    if l.strip():
        i, p, z, r = map(int, l.split())
        if z:
            at[p].append((i, z * 100000 + r))
A = []
for j in range(len(M) + 1):
    A += [(nm[i][0], k) for i, k in at.get(j, ())]
    if j < len(M):
        A.append((M[j][0], M[j][2]))
R = I.analyze(os.path.abspath('build'), os.path.abspath('build/icfsurv_old'))
dead = {n[0] for n in nm}
a = [(nn(s) if nn(s) in dead else s, k) for s, k in A]
b = [(nn(x[0][0]) if nn(x[0][0]) in dead else x[0][0], x[1] * 100000 + x[2]) for x in R['items']]
print('fitted', len(a), 'built', len(b))
for t, i, j, x, y in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
    if t != 'equal':
        print(t, a[i:j][:5], '|', b[x:y][:5])
