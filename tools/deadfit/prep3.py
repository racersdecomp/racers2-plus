"""prep2.py [--control SEED]: like prep.py but on the build that contains the stand-ins: they leave the item list and
become movable entries with their REAL (size, nrel). Allowed places: in front of an annotated function of the same object
whose original address is known, or the end of the object's functions."""
import sys,re,json
sys.path.insert(0,'build/deadfit')
src=open('build/deadfit/prep.py').read().split('# PS2 file -> our object')[0]
exec(src)
import place, random, lr2paths
def ms(s):
    m=re.match(r'\?(\w+)@(\w+)@@',s); return m and m[2]+'::'+m[1]
bl={}
for b in place.blocks(): bl.setdefault((b['name'].split('(')[0],b['file'][4:]+'.obj'),[]).append(b['name'])
mv={}
for i,(s,t) in enumerate(ids):
    k=(ms(s),objn(t))
    if k in bl and at.get((s,objn(t))) is None: mv[i]=k[0]
missing=[k for k in bl if k[0] not in mv.values()]
sel=set()
for p,tag in R['order']:
    if p is None: continue
    for sym,sec,size,sl,sn,ext,nrel,ck in R['cd'].get(p,[]):
        if sl==1 and sec.startswith('.text'): sel.add((sym,tag))
new={}; keepids=[i for i in range(len(ids)) if i not in mv]
for n,i in enumerate(keepids): new[i]=n
ann={}
for f in {b['file'] for b in place.blocks()}:
    ann[f[4:]+'.obj']={int(a,16) for a in re.findall(r'^// FUNCTION: LEGORACERS2 0x([0-9a-fA-F]+)\s*$',open(lr2paths.srcfile(f[4:]+'.obj'),encoding='latin1').read(),re.M)}
last={}
for i in keepids:
    last[ids[i][1]]=i
spots={}
for i in keepids:
    s,t=ids[i]
    if (s,t) in sel and oa[i] and oa[i] in ann.get(objn(t),()): spots.setdefault(t,[]).append((new[i],'0x%06x'%oa[i]))
for t in last: spots.setdefault(t,[]).append((new[last[t]]+1,'END'))
ctl=int(sys.argv[2]) if len(sys.argv)>2 else None
allsp=[x for v in spots.values() for x in v]
if ctl is not None: rnd=random.Random(ctl)
out='build/deadfit/real%s.txt'%('' if ctl is None else '_c%d'%ctl)
names=[]
with open(out,'w') as h:
    h.write('%d %d %d\n'%(len(keepids),len(groups),len(mv)))
    h.write(' '.join(str(keys[i]) for i in keepids)+'\n')
    for (o,mem,win),loc in zip(groups,locs): h.write('%d %d '%(o,len(mem))+' '.join('%d %d %d'%(new[m],w_,l) for m,w_,l in zip(mem,win,loc))+'\n')
    import chains
    bound,before,order=chains.constraints(); K={i:(n,objn(ids[i][1])) for i,n in mv.items()}
    bo={k:j for j,k in enumerate(order)}; none=[]
    for i,n in sorted(mv.items(),key=lambda x:(bo.get(K[x[0]],10**6),x[0])):
        sp=spots[ids[i][1]] if ctl is None else rnd.sample(allsp,len(spots[ids[i][1]]))
        lo,hi=bound.get(K[i],(0,1<<32)); al=[(p,l) for p,l in sp if lo<(1<<32 if l=='END' else int(l,16))<=hi]
        if not al: none.append(K[i])
        sp=al or sp
        h.write('%d %d %d '%(keys[i]//100000,keys[i]%100000,len(sp))+' '.join(str(a) for a,b in sp)+'\n')
        names.append((n,objn(ids[i][1]),[b for a,b in sp],[a for a,b in sp]))
    pr=[(a,b) for a,x in enumerate(names) for b,y in enumerate(names) if ((x[0],x[1]),(y[0],y[1])) in before]
    h.write('%d\n'%len(pr)+''.join('%d %d\n'%p for p in pr))
print('no place inside the bounds',none,'order pairs',len(pr))
json.dump(names,open(out+'.names','w'))
print('items',len(keepids),'groups',len(groups),'right now',now,'movable',len(mv),'blocks without an item',missing)
import statistics
print('sizes',sorted(keys[i]//100000 for i in mv),'places per function: median',statistics.median(len(n[2]) for n in names))
