"""grp.py ADDR...: members of a fold group in link order: object, symbol, original-address window, survivor mark"""
import sys,io,contextlib
q=sys.argv[1:]; sys.argv=['x']
with contextlib.redirect_stdout(io.StringIO()): exec(open('build/deadfit/prep2.py').read().split("ctl=int(sys.argv[2])")[0])
for (o,mem,win),loc in zip(groups,locs):
    if '%x'%o in q:
        print('== %x'%o,'size',keys[mem[0]]//100000,'rel',keys[mem[0]]%100000,'members',len(mem),'want',[i for i,w in zip(mem,win) if w])
        for i,w_,l in sorted(zip(mem,win,loc)): print('  ',i,'*' if w_ else ' ','%x'%l,objn(ids[i][1])[:-8],ids[i][0][:80],'S' if ids[i] in sel or (ids[i][0],ids[i][1]) in sel else 'pick')
