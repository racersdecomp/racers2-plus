"""port.py OLDNAMES NEWNAMES IN OUT: carry a solution to a remodelled population by name and place label"""
import json,sys
a=json.load(open(sys.argv[1])); b=json.load(open(sys.argv[2])); ix={(x[0],x[1]):i for i,x in enumerate(b)}
L=open(sys.argv[3]).read().split('\n'); sol={}
for l in L[1:]:
    if l.strip():
        i,p,z,r=map(int,l.split()); x=a[i]; j=ix.get((x[0],x[1]))
        if j is None: continue
        lab=x[2][x[3].index(p)] if p in x[3] else 'END'; y=b[j]
        sol[j]=(y[3][y[2].index(lab)] if lab in y[2] else y[3][0],z,r)
open(sys.argv[4],'w').write('# wrong 99: ported\n'+''.join('%d %d %d %d\n'%((j,)+sol.get(j,(b[j][3][0],0,0))) for j in range(len(b)))); print(sys.argv[4],len(sol),len(b))
