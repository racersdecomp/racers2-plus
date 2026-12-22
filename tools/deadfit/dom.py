"""domains: per stand-in: size lo, hi (16-byte sections), nrel lo, hi"""
import json,sys
sys.path.insert(0,'build/deadfit'); import place
S='build/deadfit/'; nm=json.load(open(S+'real.txt.names'))
L=open(S+'real.txt').read().split('\n'); N,G,C=map(int,L[0].split())
LIT={'cCarBuilderManager::GetCarBuilderWorldDir':6,'vzVertexPack::CheckIfReset':1,'vzTrianglePack::CheckIfReset':1,**{n:1 for n in place.LACKS}}
fx=0
with open(S+'dom.txt','w') as h:
    for i in range(C):
        z,r=map(int,L[2+G+i].split()[:2]); n=nm[i][0]; z=(z+15)//16*16
        if n in place.FORM or n=='cMemorySystem::ReadAllMemory': d=(z,z,r,r); fx+=1
        else:
            lo=max(16,(z//2+15)//16*16); hi=z*2+32; m=LIT.get(n,0); d=(max(lo,16 if not m else 32),hi,m,12 if m<6 else 16)
        h.write('%d %d %d %d\n'%d)
print('fixed',fx)
