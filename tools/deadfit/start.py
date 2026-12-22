"""start.py: the current place.json as a fit file (cur.out), for the energy of what is landed now (ignores the constraints)"""
import json
S='build/deadfit/'; pl=json.load(open(S+'place.json')); L=open(S+'real.txt').read().split('\n'); N,g,C=map(int,L[0].split()); out=['# cur']; no=0
allsp=json.load(open(S+'allspots.json')) if False else None
for i,(n,o,lab,pos) in enumerate(json.load(open(S+'real.txt.names'))):
    z,r=L[2+g+i].split()[:2]; p=pl.get(n)
    if p in lab: q=pos[lab.index(p)]
    else: q=pos[-1]; no+=1
    out.append('%d %d %s %s'%(i,q,z,r))
open(S+'cur.out','w').write('\n'.join(out)+'\n'); print('places no longer allowed',no)
