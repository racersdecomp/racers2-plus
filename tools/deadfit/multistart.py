"""multistart.py TAG BATCHES HARD WTS...: per batch 14 chains: 20 s on the decisive groups HARD, then 45 s on each weight file in turn; appends results"""
import subprocess,sys,os,random,concurrent.futures as cf
T,B,H=sys.argv[1],int(sys.argv[2]),sys.argv[3]; WS=[open(H).read().strip()]+['1' if w=='all' else open(w).read().strip() for w in sys.argv[4:]]
def wrong(f,W):
    on={g.split(':')[0] for g in W.split(',')[1:]} if W[0]=='0' else None
    return [g for g in open(f).readline().split(':')[1].split() if on is None or g in on]
def chain(k):
    prev=None; r=[]
    for s,W in enumerate(WS):
        o='%s_%s_%d.out'%(T,k,s); a=['./solve.exe','realx.txt','domx.txt',str(random.randrange(1,99999)),'20' if s==0 else '45',o]+([prev] if prev else [])
        d,t=random.choice([("0.02","0.3"),("0.05","0.3"),("0.01","0.2"),("0.05","0.2"),("0.03","0.4")])
        subprocess.run(a,env=dict(os.environ,STOP0='1',WM='4000',WDYN=d,LX='0.005',KMAX='99',KMIN='0',AL='0.12',T0=t,T1=t,WTS=W),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        w=wrong(o,W); r.append(len(w)); prev=o
        if s==0 and len(w)>2 or s==1 and len(w)>6: break
    return k,r,w,prev
for b in range(B):
    with cf.ThreadPoolExecutor(14) as ex:
        for k,r,w,p in ex.map(chain,['%d-%d'%(b,i) for i in range(14)]):
            if len(r)>1: print(r,p,' '.join(w),flush=True)
