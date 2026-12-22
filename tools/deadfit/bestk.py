"""bestk.py GLOB WTS K: best K outputs with different wrong sets"""
import glob,sys
on={g.split(':')[0] for g in open(sys.argv[2]).read().strip().split(',')[1:]}; R=[]
for f in glob.glob(sys.argv[1]):
    a=open(f).readline().split(':')[1].split(); x=frozenset(g for g in a if g in on); R.append((len(x),f,x))
R.sort(key=lambda x:x[:2]); seen=[]
for n,f,x in R:
    if all(len(x&y)<=max(len(x),len(y))//2 for y in seen): seen.append(x); print(f)
    if len(seen)==int(sys.argv[3]): break
