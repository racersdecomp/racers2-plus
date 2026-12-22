"""prep.py [--control SEED]: write model.txt for anneal.c
 items in link order with keys; fold groups with the members whose link position brackets the ORIGINAL address;
 candidate dead functions (PS2 dead-stripped, not defined by us, in a file mapped to one of our objects) with the
 link positions allowed for them (in front of any 'no duplicates' function of that object, or its end)."""
import sys,os,re,pickle,bisect,random,collections,json
sys.path.insert(0,'tools'); sys.path.insert(0,'tools/attic'); sys.path.insert(0,'tools/ps2')
import icfsurv as I
I.CRT='old'
ctl=int(sys.argv[2]) if len(sys.argv)>2 and sys.argv[1]=='--control' else None
PK='build/scratch_prep.pkl'
if not os.path.exists(PK) or os.path.getmtime(PK)<os.path.getmtime('build/LEGORacers2.map'):
    r=I.analyze(os.path.abspath('build'),os.path.abspath('build/icfsurv_old'))
    pickle.dump({k:r[k] for k in('items','rows','order','cd')},open(PK,'wb'))
R=pickle.load(open(PK,'rb')); items=R['items']
w=pickle.load(open('build/scratch_win.pkl','rb')); pair,ourf=w['pair'],w['ourf']; r2o={r:o for o,r in pair.items()}
def objn(t):
    m=re.search(r'\(([^)]+)\)',t); return os.path.basename(m[1] if m else t)
at={}
for a,l in ourf.items():
    for n,o in l: at.setdefault((n,o),a); 
name1={}
for a,l in ourf.items():
    for n,o in l: name1.setdefault(n,a)
ids=[x[0] for x in items]; keys=[x[1]*100000+x[2] for x in items]; pos={k:i for i,k in enumerate(ids)}
ingroup=set()
for gi,pred,act,sc in R['rows']:
    for k in act: ingroup.add(k)
# original address of every kept, unfolded item
oa=[None]*len(ids)
for i,k in enumerate(ids):
    if k in ingroup: continue
    a=at.get((k[0],objn(k[1])))
    if a is not None: oa[i]=r2o.get(a)
kept=[(i,oa[i]) for i in range(len(ids)) if oa[i]]
sys.path.insert(0,'tools')
import layoutscore as L
keep=L.lis_keep([a for i,a in kept]); kept=[kept[j] for j in keep]   # only functions in the original's order
kidx=[k[0] for k in kept]
WANT={0x4a3e60:'cRegisterMergedGenStatic'}   # no paired function between the two copies: the original has it behind the second factory initialiser
locs=[]; near=[]; groups=[]; bad=[]; now=0
for gi,pred,act,sc in R['rows']:
    if not sc: continue
    o=r2o.get(name1.get(act[0][0]))
    if o is None: continue
    mem=[pos[k] for k in act if k in pos]; win=[]
    for i in mem:
        j=bisect.bisect_left(kidx,i)
        A=kept[j-1][1] if j else 0; B=kept[j][1] if j<len(kept) else 1<<32
        win.append(int(A<o<B))
    if not any(win) and len(mem)>1:   # displaced neighbours: take the member nearest to the original address
        dist=[]
        for i in mem:
            j=bisect.bisect_left(kidx,i); A=kept[j-1][1] if j else 0; B=kept[j][1] if j<len(kept) else 1<<32
            dist.append(A-o if o<A else o-B)
        if min(dist)<0x3000: win=[int(d==min(dist)) for d in dist]; near.append('%06x:%s:%x'%(o,objn(ids[mem[win.index(1)]][1]),min(dist)))
    if o in WANT: win=[int(WANT[o] in ids[i][0]) for i in mem]
    if not any(win) or len(mem)<2: bad.append('%06x:%s'%(o,[(objn(ids[i][1]),'%x'%(kept[bisect.bisect_left(kidx,i)-1][1]),'%x'%(kept[min(bisect.bisect_left(kidx,i),len(kept)-1)][1])) for i in mem][:4])); continue
    loc=[]
    for i,wn in zip(mem,win):
        j=bisect.bisect_left(kidx,i); loc.append(o if wn else (kept[j-1][1] if j else 0x401000))
    locs.append(loc); groups.append((o,mem,win)); now+=win[mem.index(pos[act[0]])]
# PS2 file -> our object, by majority of the class::method names it defines
db=json.load(open('build/ps1/ps2db.json')) if os.path.exists('build/ps1/ps2db.json') else json.load(open('build/ps1/ps2db.json'))
def cm(d):
    p=re.sub(r'\(.*$','',d).split('::'); return '::'.join(p[-2:]) if len(p)>1 else None
ff=collections.defaultdict(collections.Counter)
for f in db['funcs']:
    c=cm(f.get('name','') or '')
    if c and f.get('file'): ff[c][f['file']]+=1
def ms(s):
    m=re.match(r'\?\?([01])(\w+)@@',s)
    if m: return m[2]+'::'+('~' if m[1]=='1' else '')+m[2]
    m=re.match(r'\?(\w+)@(\w+)@@',s); return m and m[2]+'::'+m[1]
vote=collections.defaultdict(collections.Counter); sel={}; span=collections.defaultdict(list)
for i,k in enumerate(ids): span[k[1]].append(i)
for p,tag in R['order']:
    if p is None or ('.lib' in tag.lower() and 'engine.lib' not in tag.lower()): continue
    for sym,sec,size,sl,sn,ext,nrel,ck in R['cd'].get(p,[]):
        if sl==1 and sec.startswith('.text'):
            sel[(sym,tag)]=1; c=ms(sym)
            for f in (ff.get(c) or {}): vote[f][tag]+=1
dead=collections.defaultdict(list)
for l in open('build/deadfit/deadgap.tsv'):
    f,d=l.rstrip('\n').split('\t'); dead[f].append(d)
cand=[]; nomap=[]
for f,l in dead.items():
    if not vote.get(f): nomap.append((f,len(l))); continue
    t=vote[f].most_common(1)[0][0]; s=span.get(t)
    if not s: nomap.append((f,len(l))); continue
    allow=[i for i in s if sel.get(ids[i])]+[s[-1]+1]
    for d in l:
        if re.search(r'~|@|operator',d): continue
        cand.append((d,t,allow))
if ctl is not None:
    rnd=random.Random(ctl); ext=[i for i,k in enumerate(ids) if sel.get(k)]
    cand=[(d,'random',sorted(rnd.sample(ext,len(a)) if len(a)<len(ext) else a)) for d,t,a in cand]
out='build/deadfit/model%s.txt'%('' if ctl is None else '_c%d'%ctl)
with open(out,'w') as h:
    h.write('%d %d %d\n'%(len(ids),len(groups),len(cand)))
    h.write(' '.join(map(str,keys))+'\n')
    for (o,mem,win),loc in zip(groups,locs): h.write('%d %d '%(o,len(mem))+' '.join('%d %d %d'%x for x in zip(mem,win,loc))+'\n')
    for d,t,a in cand: h.write('%d '%len(a)+' '.join(map(str,a))+'\n')
json.dump([(d,t) for d,t,a in cand],open(out+'.names','w'))
print('groups',len(groups),'right now',now,'| no member brackets:',bad)
print('candidates',len(cand),'in',len({t for d,t,a in cand}),'objects; unmapped files',nomap)

print('nearest member used:',near)
