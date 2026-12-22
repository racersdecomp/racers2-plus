"""search.py TAG WTS|all ROUNDS SECS SEEDOUT|fresh...: islands; 14 runs a round, each island keeps its own best 2; an island 5 or more behind the leader restarts fresh"""
import subprocess,sys,os,random
T,w,R,S=sys.argv[1],sys.argv[2],int(sys.argv[3]),sys.argv[4]; W='1' if w=='all' else open(w).read().strip(); on={g.split(':')[0] for g in W.split(',')[1:]} if W.split(',')[0]=='0' else set()
def score(f):
    a=open(f).readline().split(':')[1].split(); x=[g for g in a if not on or g in on]; return len(x),x
I=[[] if s=='fresh' else [(99,s)] for s in sys.argv[5:]]; n=len(I)
P=[("0.02","0.3"),("0.05","0.3"),("0.01","0.2"),("0.05","0.2"),("0.02","0.15"),("0.1","0.4"),("0.03","0.25"),("0.02","0.5")]
for r in range(R):
    ps=[]
    for i in range(14):
        k=i%n; d,t=random.choice(P); o='%s_%d_%d.out'%(T,r,i); a=['./solve.exe','realx.txt','domx.txt',str(random.randrange(1,99999)),S,o]
        if I[k]: a.append(I[k][(i//n)%len(I[k])][1])
        e=dict(os.environ,STOP0='1',WM=random.choice(['1500','4000','8000','20000']),WDYN=d,LX='0.005',KMAX='99',KMIN='0',AL=random.choice(['0.12','0.05','0.25']),T0=t,T1=t,WTS=W)
        ps.append((k,o,subprocess.Popen(a,env=e,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)))
    for k,o,p in ps:
        p.wait()
        if os.path.exists(o): I[k].append((score(o)[0],o))
    for k in range(n): I[k]=sorted(I[k])[:2]
    b=min(x[0] for x in I); print(r,[x[0][0] for x in I],b[1],score(b[1])[1],flush=True)
    if b[0]==0: break
    for k in range(n):
        if r>=2 and I[k][0][0]>=b[0]+5: I[k]=[]
