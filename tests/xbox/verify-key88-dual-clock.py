#!/usr/bin/env python3
"""Read V2 dual-clock guest evidence; never turn one clock into the other."""
import argparse,statistics,struct
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('raw',type=Path);p.add_argument('--host-sanity',action='store_true');a=p.parse_args()
raw=a.raw.read_bytes();assert len(raw)==976,len(raw);v=struct.unpack('<244I',raw)
assert v[0:7]==(0x4b384432,2,1024,914,110,3,6),v[:7]
assert v[-3:]==(0x454e4432,0,0x50415353),('native terminal',v[-4:],'clock/header',v[:36])
f=v[7]|v[8]<<32;assert 1000<=f<=0xffffffff
assert v[9]<=v[10]<=v[11]<=v[12] and v[13]<=v[14]<=v[15]<=v[16]
imin,imax,pos=v[17:20];assert 4<=pos<=16 and 0<imin<=imax and imin<=1000000
assert f//100<=v[20]<=f*4 and 100000<=v[21]<=40000000
rq=max(f//(2000 if a.host_sanity else 12),200*(v[11]+1))
ri=max(5000 if a.host_sanity else 600000,200*(v[15]+1),48*imin)
assert v[22:24]==(rq,ri) and min(v[32],v[34])>=rq and min(v[33],v[35])>=ri
reps=v[24];assert reps in (16,32,64,128,256,512,1024,2048)
assert v[25:32]==(1024*reps,3*6*2*1024*reps,3072,914*reps,3*6*2*914*reps,244,0x32434c4b)
assert v[240]==(4*reps-32)*914+6*reps*1024+36*reps*914
def qual(olds,news,orders,noise,sgn):
    factors=[(x/y if sgn==1 else y/x) for x,y in zip(olds,news)]
    qualified=[(x-y)*sgn>delta for x,y,delta in zip(olds,news,noise)]
    return (statistics.median(factors)>1.03 and
            all(statistics.median([r for r,o in zip(factors,orders) if o==k])>1 for k in (0,1))),qualified
print(('HOST PROTOCOL ONLY' if a.host_sanity else 'GUEST V2 isolated CPU comparison'),
      'QPC Hz',f,'counter read min/median/p95/max',v[9:13],'; interrupt read min/median/p95/max (100ns)',v[13:17],
      '; observed positive interrupt increments min/max,count',imin,imax,pos)
print(f'Same idle interval: QPC-domain {v[20]*1000/f:.3f} ms, interrupt-domain {v[21]/10000:.3f} ms; stored ratio {v[20]*10000000/f/v[21]:.4f} (diagnostic only: never a conversion).')
print('Single fixed work size:',reps,'sweeps /',v[25],'calls per arm;',v[26],'actual paired timed calls.')
names=['synthetic balanced mismatch blocks','forced first-block mismatches','forced last-word mismatches']
hists=[(16,16,16,16,16,15,15),(110,0,0,0,0,0,0),(0,0,0,0,0,0,110)]
for sc in range(3):
    row=v[36+68*sc:36+68*(sc+1)];assert row[0]==sc and row[1:8]==hists[sc]
    assert row[8:12]==(15,0xf3e11109,(0x2a if sc%2==0 else 0x15),6)
    old=[row[20+8*j:24+8*j] for j in range(6)];new=[row[24+8*j:28+8*j] for j in range(6)]
    for q,i,b,e in old+new:
        assert q>=rq//2 and i>=ri//2 and b+e<=q//20
    floora=row[12:16];floorb=row[16:20];assert floora[0] and floorb[0]
    orders=[(sc+p)&1 for p in range(6)]
    if a.host_sanity: print(names[sc],': 3x AB / 3x BA, both real clock channels and all checksums passed; no host ratios.');continue
    print('\n'+names[sc]+':')
    verdict=[]
    for j,(label,hertz) in enumerate([('QPC',f),('interrupt',10000000)]):
        x=[s[j] for s in old];y=[s[j] for s in new];z=[a/b for a,b in zip(x,y)];med=statistics.median
        noise=([xo[2]+xo[3]+xn[2]+xn[3]+2*(v[11]+1) for xo,xn in zip(old,new)]
               if j==0 else [2*imin+2*(v[15]+1)]*6)
        verdict.append([qual(x,y,orders,noise,sgn) for sgn in (1,-1)])
        print(f'  {label}-domain median old/new {med(z):.4f}x [min {min(z):.4f}, max {max(z):.4f}]; '
              f'AB {med([k for k,o in zip(z,orders) if o==0]):.4f}, BA {med([k for k,o in zip(z,orders) if o==1]):.4f}.')
        print(f'    Domain-equivalent ns/call (common loop included), old {med(x)*1e9/hertz/v[25]:.2f}, new {med(y)*1e9/hertz/v[25]:.2f}; '
              f'floor ticks {floora[j]}/{floorb[j]} unadjusted.')
    for k,(x,y) in enumerate(zip(old,new)):
        print('  ',('BA' if orders[k] else 'AB'),k+1,'old (Q, I, preQ, postQ)',tuple(x),'new',tuple(y))
    direction='inconclusive (timing noise, resolution, clock or order disagreement)'
    for j,word in [(0,'faster'),(1,'slower')]:
        (q_ok,q_qualified),(i_ok,i_qualified)=verdict[0][j],verdict[1][j]
        if q_ok and i_ok and sum(q and i for q,i in zip(q_qualified,i_qualified))>=5:
            direction='fixed88 consistently '+word+' for this isolated workload'
    print('  Dual-domain result:',direction)
print('PASS protocol. Independent elapsed domains, not physical Xbox cycles or title FPS.')
