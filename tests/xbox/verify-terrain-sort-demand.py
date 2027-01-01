#!/usr/bin/env python3
"""Validate terrain sort's already-executed real link walks. No ordering or FPS inference."""
import argparse,re
a=argparse.ArgumentParser(description=__doc__);a.add_argument('log');a.add_argument('--min-tick',type=int,default=0)
a.add_argument('--min-peak',type=int,default=0);a=a.parse_args()
profile={};patch={};base={};hist={}
tags=[(profile,r'TEST NV2A PROFILE tick (\d+) span \d+ flips (\d+) '),
 (base,r'TEST TERRAIN KEY tick (\d+) patches/nodes (\d+) (\d+) '),
 (patch,r'TEST TERRAIN SORT tick (\d+) patches/nodes/dropped (\d+) (\d+) (\d+) forward/back/interior (\d+) (\d+) (\d+) hops/comparisons/peak (\d+) (\d+) (\d+)'),
 (hist,r'TEST TERRAIN SORT HIST tick (\d+) bins0/1/2/4/8/16/32/64/128'+r' (\d+)'*9)]
tags=[(d,re.compile(rx)) for d,rx in tags]
for line in open(a.log,errors='replace'):
    for d,rx in tags:
        if m:=rx.search(line):
            t,*v=map(int,m.groups())
            if t<a.min_tick:continue
            if t in d and v!=d[t]:raise SystemExit(f'divergent repeated sort window {t}')
            d[t]=v
if not patch or set(patch)!=set(hist) or base and set(patch)!=set(base):raise SystemExit('missing paired sort window')
L=[0,1,2,4,8,16,32,64,128];H=[0,1,3,7,15,31,63,127,4095]
for t,v in patch.items():
    p,n,drop,f,b,inter,walk,cmp,peak=v;h=hist[t]
    if max(v+h)==4294967295:raise SystemExit(f'counter saturation prevents exact totals at tick {t}')
    if profile.get(t)!=[30] or base and base[t]!=[p,n]:raise SystemExit(f'30-flip/terrain owner mismatch at {t}')
    if not (sum(h)==n and h[0]<=p and f+b+h[0]==n and inter<=f+b and walk>=f+b and cmp==walk+inter):
        raise SystemExit(f'sort accounting mismatch at tick {t}: {v}, {h}')
    ok=not n and not peak or (0<=peak<=4095 and any(k and lo<=peak<=hi for k,lo,hi in zip(h,L,H)))
    if not ok or any(k and lo>peak for k,lo in zip(h,L)) or not(sum(x*y for x,y in zip(h,L))<=walk<=sum(x*min(y,peak) for x,y in zip(h,H))):
        raise SystemExit(f'sort histogram or maximum mismatch at {t}')
v=[sum(r[j] for r in patch.values()) for j in range(8)];peak=max(r[8] for r in patch.values())
h=[sum(r[j] for r in hist.values()) for j in range(9)]
print(f'PASS: {len(patch)} paired windows; patches/nodes/fullDrops={v[:3]}, forward/back/interior={v[3:6]}, '
      f'actual hops/comparisons={v[6:]}, largest {peak}, histogram {h}. No timing inference.')
if peak<a.min_peak:raise SystemExit(f'peak {peak} below requested {a.min_peak}')
