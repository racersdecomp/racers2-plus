"""prepx.py: real.txt + optional dead PS2 functions without a body (each may be absent): realx.txt, domx.txt"""
import sys,io,contextlib,re,json,collections
sys.path.insert(0,'build/deadfit')
src=open('build/deadfit/prep3.py').read()
exec(src.split("ctl=int(sys.argv[2])")[0].replace("exec(src)","exec(src)"))
import chains,place
full=open('build/deadfit/prep.py').read()
i=full.index('# PS2 file -> our object'); j=full.index("cand=[]; nomap=[]"); part=full[i:j]
part=part.replace("for p,tag in R['order']:","for p,tag in R['order']:",1)
sel_old=sel; exec(part); 
vt=vote; sel=sel_old
S='build/deadfit/'
names=json.load(open(S+'real.txt.names')); have={n for n,o,a,b in names}
objtag={}
for t in last: objtag[objn(t)]=t
EXCL=set('''cModelTracker::GetLoadedModelPointer cModelTracker::StoreNewModel cModelTracker::AddNewReference cModelFileInfo::StoreNewRecord
sStoryData::SetCharacter sStoryData::SetCarCreationData cEventList::GetObject cScreenSnow::GetRandomPos cScreenSnow::Regenerate cScreenRain::Regenerate
cFile::IsCatFile cCollisionObject::GetRadius cTGABitmap::GetBitmapData
scTest::Reset scTest::GetObj0 scTest::GetObj1 scTest::GetTest scTestList::AddNewTest scTestList::GetInfo'''.split())
# op320: IsCatFile, GetRadius and GetBitmapData are live inline members on PC; the next five have no declaration in our headers
EXCL|=set('cChatHandler::Initialise cChatHandler::Shutdown cGoldenBrickAwards::AwardAll cStoryManager::NewStoryWorldAvailable cObjectControl::SetSleepingRender'.split())
PS2ONLY=('cSif::','cPS2','sPS2','sDstVert')
fake=[]; un=collections.Counter()
for f,l in dead.items():
    if not vt.get(f): un[f]+=len(l); continue
    t=vt[f].most_common(1)[0][0]
    if t not in spots: un[f]+=len(l); continue
    for d in l:
        if re.search(r'@|operator',d): continue
        k=cm(d) 
        if not k or k in have or k in EXCL or k.startswith(PS2ONLY): continue
        c=k.split('::')
        if c[0]==c[1] or c[1].startswith('~'): continue
        if (k,objn(t)) in {(x[0],x[1]) for x in fake}: continue
        fake.append((k,objn(t),t,d))
bl=place.blocks(); real=len(bl)
place_blocks=bl+[dict(name=k,file='src/'+o[:-4],anchor='END',text='') for k,o,t,d in fake]
place.blocks=lambda: place_blocks
bound,before,order=chains.constraints()
L=open(S+'real.txt').read().rstrip('\n').split('\n'); N,G,C=map(int,L[0].split())
bo={k:i for i,k in enumerate(order)}
allx=[(names[i][0],names[i][1],None,None,i) for i in range(C)]+[(k,o,t,d,None) for k,o,t,d in fake]
idx=sorted(range(len(allx)),key=lambda q:(bo.get((allx[q][0],allx[q][1]),10**6),q))
D=open(S+'dom.txt').read().split('\n'); out=[]; dom=[]; nm=[]
K={}
for n,q in enumerate(idx):
    k,o,t,d,i=allx[q]; K[(k,o)]=n
    if i is not None: tag=objtag[o]
    else: tag=t
    sp=spots[tag]; lo,hi=bound.get((k,o),(0,1<<32)); al=[(p,l) for p,l in sp if lo<(1<<32 if l=='END' else int(l,16))<=hi] or sp
    if i is not None: z,r=L[2+G+i].split()[:2]; dom.append(D[i]+' 0'); 
    else: z,r=48,2; dom.append('16 128 0 6 1')
    out.append('%s %s %d '%(z,r,len(al))+' '.join(str(a) for a,b in al)); nm.append((k,o,[b for a,b in al],[a for a,b in al],i,d))
pr=sorted((K[a],K[b]) for a,b in before if a in K and b in K)
with open(S+'realx.txt','w') as h:
    h.write('%d %d %d\n'%(N,G,len(allx))+'\n'.join(L[1:2+G])+'\n'+'\n'.join(out)+'\n%d\n'%len(pr)+''.join('%d %d\n'%p for p in pr))
open(S+'domx.txt','w').write('\n'.join(dom)+'\n'); json.dump(nm,open(S+'realx.txt.names','w'))
print('real',C,'optional',len(fake),'pairs',len(pr),'bad order',sum(a>b for a,b in pr),'unmapped files',dict(un))
