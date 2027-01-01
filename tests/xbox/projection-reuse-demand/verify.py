#!/usr/bin/env python3
"""Verify selected complete game windows; this is demand, never speed/FPS."""
import argparse, re
from collections import Counter
P=argparse.ArgumentParser(description=__doc__)
P.add_argument("log");P.add_argument("--min-tick",type=int,default=0);P.add_argument("--max-tick",type=int,default=2**32-1)
P.add_argument("--min-samples",type=int,default=1);P.add_argument("--min-world",type=int,default=1)
a=P.parse_args(); by=[{} for _ in range(5)]
rx=[
 r"TEST NV2A PROFILE tick (\d+) span \d+ flips (\d+) ",
 r"TEST PROJECTION SAMPLE tick (\d+) calls/chosen/good/drop/nested/sat"+r" (\d+)"*6+r" runs/resets/state"+r" (\d+)"*3,
 r"TEST PROJECTION ROUTE tick (\d+) screen/inside/empty/cut"+r" (\d+)"*4+r" world hist0/1/2/3"+r" (\d+)"*4+r" inside hist0/1/2/3"+r" (\d+)"*4,
 r"TEST PROJECTION CORNERS tick (\d+) world/raw/compatible/exact/conflict/all3fallback/collisions"+r" (\d+)"*7,
 r"TEST PROJECTION POSITION tick (\d+) raw/compatible/exact/conflict/all3fallback/collisions/payload"+r" (\d+)"*7+r" hist0/1/2/3"+r" (\d+)"*4,
]
rx=list(map(re.compile,rx))
for line in open(a.log,errors="replace"):
    for i,r in enumerate(rx):
        if (m:=r.search(line)):
            t,*v=map(int,m.groups())
            if not a.min_tick<=t<=a.max_tick:continue
            if t in by[i] and by[i][t]!=v:raise SystemExit(f"conflicting row at tick {t}")
            by[i][t]=v
if not by[0] or any(set(x)!=set(by[0]) for x in by[1:]):raise SystemExit("missing or unmatched projection windows")
tot=Counter();ticks=sorted(by[0]);wt=lambda h:sum(k*n for k,n in enumerate(h))
for t in ticks:
    flips,=by[0][t];calls,chosen,good,drop,nested,sat,runs,resets,changes=by[1][t]
    sc,inside,empty,cut,*hist=by[2][t];wh=hist[:4];ih=hist[4:]
    corners,raw,comp,exact,conf,fall,coll=by[3][t];ph,pc,pe,pf,pa,pcol,pay,*pos=by[4][t];world=inside+empty+cut
    checks=[flips==30,0<=good==chosen<=calls,not(drop or nested or sat),world==sum(wh),inside==sum(ih)==sum(pos),
            all(y<=x for x,y in zip(wh,ih)),corners==3*world,0<=exact<=comp<=raw<=corners,
            0<=pe<=pc<=ph<=corners,exact==wt(ih),wt(wh)==comp,pe==wt(pos),
            raw+coll<=corners,ph+pcol<=corners,not(conf or fall or pf or pa or pay),
            (not (world+sc) or good and runs),not (world+sc or runs or resets) or good>0]
    if not all(checks):raise SystemExit(f"invalid projection provenance/counters at {t}, checks {[i for i,x in enumerate(checks) if not x]}")
    tot.update(dict(calls=calls,samples=good,world=world,inside=inside,screen=sc,empty=empty,cut=cut,corners=corners,
                    raw=raw,exact=exact,full_all3=ih[3],pos_raw=ph,pos_exact=pe,pos_all3=pos[3],collisions=coll,pos_collisions=pcol,
                    state_changes=changes,runs=runs,resets=resets))
if tot['samples']<a.min_samples or tot['world']<a.min_world:raise SystemExit("insufficient completed world samples")
print(f"PASS {len(ticks)} complete windows {ticks[0]}..{ticks[-1]}: "+", ".join(f"{k}={v}" for k,v in tot.items()))
print("Conservative bounds from two independent 256-slot tables, same draw and FP admission only; not an FPS prediction or title speed change.")
