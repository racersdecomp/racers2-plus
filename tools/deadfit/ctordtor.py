"""folded or unaddressed ctors/dtors: line order violations, and dtors with something between them and their ctor"""
import re,collections,sys
sys.path.insert(0,'tools'); import lr2paths
gap=collections.Counter()
for f in lr2paths.src_files('.cpp'):
    L=open(f,encoding='latin1').read().split('\n'); D=[]
    for i,l in enumerate(L):
        m=re.match(r'^(?:[\w\*&<> ]+ )?\**(\w+)::(~?\w+)\(',l)
        if m and not l.rstrip().endswith(';') and '=' not in l.split('(')[0]:
            a=next((L[j] for j in range(i-1,max(0,i-6),-1) if L[j].startswith('// FUNCTION')),''); D.append((i+1,m[1],m[2],a[14:]))
    for q,(i,c,n,a) in enumerate(D):
        if n=='~'+c:
            ct=[k for k,x in enumerate(D) if x[1]==c and x[2]==c]
            if ct:
                g=q-ct[-1]; fo='FOLDED' in a or 'FOLDED' in D[ct[-1]][3]
                if not fo: gap[g if g<3 else '3+']+=1
                if fo and g!=1: print(f,i,c,'gap',g,a[14:],'ctor',D[ct[-1]][3][13:])
            elif 'FOLDED' in a: print(f,i,c,'no ctor here; class functions at',[(x[0],x[2]) for x in D if x[1]==c and x[2]!=n][:3], 'prev',D[q-1][1:3])
print('addressed pairs, functions between ctor and dtor:',gap)
