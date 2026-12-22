"""solio.py save SOL TSV | load TSV SOL: a solution as text by function name, object and place label (survives a remodel)"""
import json,sys
b=json.load(open('realx.txt.names')); mode,src,dst=sys.argv[1:4]
if mode=='save':
    L=open(src).read().split('\n'); o=[L[0]+'  (function, object, in front of, padded size, relocations)']
    for l in L[1:]:
        if l.strip():
            i,p,z,r=map(int,l.split()); x=b[i]
            if z: o.append('\t'.join([x[0],x[1],x[2][x[3].index(p)],str(z),str(r)]))
    open(dst,'w',newline='\n').write('\n'.join(o)+'\n'); print(len(o)-1,'functions')
else:
    S={}
    for l in open(src):
        if l[0]!='#': v=l.rstrip('\n').split('\t'); S[(v[0],v[1])]=v[2:]
    out=[]; lost=0
    for j,y in enumerate(b):
        s=S.pop((y[0],y[1]),None)
        if s is None: out.append('%d %d 0 0'%(j,y[3][0])); continue
        if s[0] not in y[2]: lost+=1
        out.append('%d %d %s %s'%(j,y[3][y[2].index(s[0])] if s[0] in y[2] else y[3][0],s[1],s[2]))
    open(dst,'w').write('# wrong 99: loaded\n'+'\n'.join(out)+'\n'); print('places lost',lost,'functions gone',len(S))
