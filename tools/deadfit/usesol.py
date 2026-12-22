"""usesol.py SOL [MODEL]: write place.json from an anneal solution on the real-size model"""
import json,sys
S='build/deadfit/'; names=json.load(open(S+(sys.argv[2] if len(sys.argv)>2 else 'real.txt')+'.names'))
L=open(sys.argv[1]).read().split('\n'); print(L[0][:200]); out={}
for l in L[1:]:
    if l.strip():
        i,p,z,r=map(int,l.split()); n,o,lab,pos=names[i]; out[n]=lab[pos.index(p)]
json.dump(out,open(S+'place.json','w'),indent=0); print(len(out),'placed')
