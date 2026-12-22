"""folded functions whose class+name PS2 has in a file that maps to another of our objects (map = majority of the addressed functions)"""
import re,glob,collections,sys
sys.path.insert(0,'tools'); import lr2paths
sys.path.insert(0,'tools/ps2'); import unref
M=unref.MAP; ps=collections.defaultdict(set); order=collections.defaultdict(list)
for l in open(M,encoding='latin-1'):
    m=re.match(r'\s+([0-9A-F]{8}) ([0-9A-F]{8}) \.text\s+(\S.*?)\t\((.*?)\s*\)',l)
    if m:
        n=re.sub(r'\(.*','',m[3]).strip(); ps[n].add(m[4]); order[m[4]].append(n)
ours=[]
for f in lr2paths.src_files('.cpp'):
    L=open(f,encoding='latin1').read().split('\n')
    for i,l in enumerate(L):
        m=re.match(r'^(?:[\w\*&<>:, ]+ )?[\*&]*(\w+::~?\w+)\(',l)
        if m and not l.rstrip().endswith(';'):
            a=next((L[j] for j in range(i-1,max(0,i-6),-1) if L[j].startswith('// FUNCTION')),None)
            if a: ours.append((lr2paths.unit_name(f),i+1,m[1],'FOLDED' in a,a.split()[3]))
vote=collections.defaultdict(collections.Counter)
for f,i,n,fo,a in ours:
    if not fo and len(ps.get(n,()))==1: vote[next(iter(ps[n]))][f]+=1
bad=0
for f,i,n,fo,a in ours:
    if fo and len(ps.get(n,()))==1:
        p=next(iter(ps[n])); v=vote.get(p)
        if v and v[f]==0:
            o=order[p]; k=o.index(n); print(f,i,n,a,'PS2',p,'->',v.most_common(2),'after',o[k-1] if k else '-','before',o[k+1] if k+1<len(o) else '-'); bad+=1
print('folded',sum(x[3] for x in ours),'with one PS2 file',sum(x[3] and len(ps.get(x[2],()))==1 for x in ours),'in another object',bad)
