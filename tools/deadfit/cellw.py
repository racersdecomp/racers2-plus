"""cellw.py MAXKEY [EXCLUDE,...]: weights for groups up to key MAXKEY only"""
import sys
L=open('realx.txt').read().split('\n'); N,G,C=map(int,L[0].split()); key=list(map(int,L[1].split())); x=set(sys.argv[2].split(',')) if len(sys.argv)>2 else set()
print('0,'+','.join('%06x:1'%int(v[0]) for v in (L[2+i].split() for i in range(G)) if key[int(v[2])]<=int(sys.argv[1]) and '%06x'%int(v[0]) not in x and v[0] and '%x'%int(v[0]) not in x))
