#!/usr/bin/env python3
"""Reconcile actual ordered terrain reservations, original key equality, and 30-flip coverage. No timing claim."""
import argparse,re
p=argparse.ArgumentParser(description=__doc__);p.add_argument('log');p.add_argument('--min-tick',type=int,default=0)
p.add_argument('--require-reuse',action='store_true');a=p.parse_args()
prof={};terrain={};runs={}
rx=re.compile(r"TEST TERRAIN RUN tick (\d+) attempts/accepted/failed (\d+) (\d+) (\d+) started/extended (\d+) (\d+) same/equal/different (\d+) (\d+) (\d+) unexpected (\d+)")
rt=re.compile(r"TEST TERRAIN KEY tick (\d+) patches/nodes (\d+) (\d+) eligible/eligibleNodes (\d+) (\d+) admitted/materialized (\d+) (\d+) classes0/1/2 (\d+) (\d+) (\d+)")
rp=re.compile(r"TEST NV2A PROFILE tick (\d+) span \d+ flips (\d+) ")
for line in open(a.log,errors='replace'):
    for store,pattern in ((prof,rp),(terrain,rt),(runs,rx)):
        if m:=pattern.search(line):
            t,*vals=map(int,m.groups())
            if t<a.min_tick:continue
            if t in store and store[t]!=vals:raise SystemExit(f'divergent duplicate tick {t}')
            store[t]=vals
if not runs or set(terrain)!=set(runs):raise SystemExit('missing paired terrain-key/run rows')
for t,v in runs.items():
    if prof.get(t)!=[30]:raise SystemExit(f'no matched 30-flip window for {t}')
    patches,nodes,eligible,enodes,admit,built,z,o,two=terrain[t]
    if not (eligible<=patches and built<=admit<=enodes<=nodes and z+o+two==eligible and built==o+2*two):
        raise SystemExit(f'terrain-key demand disagrees at {t}')
    attempts,ok,failed,started,ext,same,eq,diff,unexpected=v
    if unexpected or not(attempts==admit==ok+failed and ok==started+ext and same==eq+diff and
                         same<=ok and eq<=ext and diff<=started):
        raise SystemExit(f'terrain-run demand disagrees at {t}: {v}')
total=[sum(row[i] for row in runs.values()) for i in range(9)]
print(f'PASS: {len(runs)} paired 30-flip windows; actual attempts/accepted/failed={total[:3]}, '
      f'new/extended draw runs={total[3:5]}, contiguous same-cull successful candidates/equal/different={total[5:8]}. '
      'Original byte equality actually ran; no render or performance inference.')
if a.require_reuse and (not total[6] or total[7]):raise SystemExit('contiguous same-cull reuse not established')
