"""cellord.py OUT KEY: final order of the cell KEY (size*100000+rel) for a solution, survivors marked, and which pivots put them there"""
import sys
F='build/deadfit/'
sys.path.insert(0,'tools/attic'); sys.path.insert(0,'tools'); import icfsurv as I
import collections
L=open(F+'realx.txt').read().split('\n'); N,G,C=map(int,L[0].split()); key=list(map(int,L[1].split()))
g=[]
for l in L[2:2+G]:
    v=list(map(int,l.split())); g.append(('%06x'%v[0],[(v[2+3*i],v[3+3*i]) for i in range(v[1])]))
h=open(F+sys.argv[1]); print(h.readline().strip()); at=collections.defaultdict(list)
for l in h:
    i,p,z,r=map(int,l.split())
    if z: at[p].append((i,z*100000+r))
a=[]
for j in range(N+1):
    for i,k in at.get(j,()): a.append((k,-1-i))
    if j<N: a.append((key[j],j))
K=int(sys.argv[2]); own={m:(n,w) for n,ms in g for m,w in ms}
print('items',len(a),'cell',sum(k==K for k,_ in a))
s=[x for x in I.sort_old(a,lambda x:x[0]) if x[0]==K]
print(' '.join((str(x[1]) if x[1]>=0 else 'D%d'%(-1-x[1]))+(('*' if own[x[1]][1] else '')+':'+own[x[1]][0] if x[1] in own else '') for x in s[:int(sys.argv[3]) if len(sys.argv)>3 else 40]))
