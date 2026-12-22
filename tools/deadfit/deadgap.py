"""deadgap.py: PS2 dead-stripped (never called out of line) functions that no object of ours defines.
Compares class::method with the COMDAT/extern symbols of our objects (coff symbol tables via dumping names)."""
import sys, os, re, struct, glob, collections
R=os.path.abspath('.'); sys.path.insert(0,'tools/ps2')
import tuinlines as T, unref, mwdemangle
def syms(p):
    b=open(p,'rb').read()
    m,ns,ts,ptr,n,opt,ch=struct.unpack_from('<HHIIIHH',b,0)
    if m!=0x14c: return
    st=ptr+18*n; i=0
    while i<n:
        o=ptr+18*i; nm=b[o:o+8]
        val,sec,ty,sc,aux=struct.unpack_from('<IhHBB',b,o+8)
        if nm[:4]==b'\0\0\0\0':
            q=st+struct.unpack('<I',nm[4:])[0]; s=b[q:b.index(b'\0',q)]
        else: s=nm.rstrip(b'\0')
        if sec>0 and ty==0x20: yield s.decode('latin1')
        i+=1+aux
ours=collections.defaultdict(set)
objs=[p for p in glob.glob('build/**/*.obj',recursive=True) if 'CMakeFiles' in p and 'scratch' not in p and 'nodebug' not in p]
for p in objs:
    for s in syms(p):
        m=re.match(r'\?\?([01])(\w+)@@',s)
        if m: ours[m[2]+'::'+('~' if m[1]=='1' else '')+m[2]].add(os.path.basename(p)); continue
        m=re.match(r'\?(\w+)@(\w+)@@',s)
        if m: ours[m[2]+'::'+m[1]].add(os.path.basename(p)); continue
        m=re.match(r'\?(\w+)@@',s)
        if m: ours[m[1]].add(os.path.basename(p)); continue
        m=re.match(r'\?\?(\w)(\w+)@@',s)
        if m: ours[m[2]+'::operator'].add(os.path.basename(p))
print('objects',len(objs),'names',len(ours))
have=0; miss=collections.defaultdict(list)
for s,f in unref.unref_syms():
    d=unref.demangle(s)
    if '(' not in d: continue
    k=d.split('(')[0].strip()
    if 'operator' in k: k=k.split('::')[0]+'::operator'
    if k in ours or k.split('::')[-1] in ours and '::' not in k: have+=1
    else: miss[f].append(d)
n=sum(map(len,miss.values()))
print('dead functions: defined by us',have,'absent',n,'in',len(miss),'files')
out=open('build/deadfit/deadgap.tsv','w')
for f in sorted(miss,key=lambda f:-len(miss[f])):
    print('%3d %-34s %s'%(len(miss[f]),f,'; '.join(x.split('(')[0] for x in miss[f])[:230]))
    for d in miss[f]: out.write(f+'\t'+d+'\n')
