#!/usr/bin/env python3
"""Validate unique 30-flip terrain-key demand windows. This is not an FPS test."""
import argparse,re
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("log");p.add_argument("--require-reuse",action="store_true")
p.add_argument("--min-tick",type=int,default=0)
a=p.parse_args();rows={};profiles={}
rx=re.compile(r"TEST TERRAIN KEY tick (\d+) patches/nodes (\d+) (\d+) eligible/eligibleNodes (\d+) (\d+) admitted/materialized (\d+) (\d+) classes0/1/2 (\d+) (\d+) (\d+)")
rp=re.compile(r"TEST NV2A PROFILE tick (\d+) span \d+ flips (\d+) ")
for line in open(a.log,errors="replace"):
    m=rp.search(line)
    if m:
        t,flips=map(int,m.groups())
        assert t not in profiles or profiles[t]==flips,("duplicate profile",t)
        profiles[t]=flips
    m=rx.search(line)
    if not m:continue
    t,*counts=map(int,m.groups())
    if t<a.min_tick:continue
    assert t not in rows or rows[t]==counts,("divergent duplicate",t)
    rows[t]=counts
if not rows:raise SystemExit("No completed terrain-key demand windows in selection")
for t,r in rows.items():
    patches,nodes,eligible,enodes,admit,built,zero,one,two=r
    if profiles.get(t)!=30:raise SystemExit(f"missing matched 30-flip profile: tick {t}")
    if not (eligible<=patches and built<=admit<=enodes<=nodes and zero+one+two==eligible):
        raise SystemExit(f"terrain-key coverage accounting disagrees: tick {t}: {r}")
    # A base class can theoretically force a rekey if its raw non-NONE cull
    # changes. The present patch fixes it to one actual value. Report if that
    # source invariant ever changes rather than silently inventing saved calls.
    if built!=one+two*2:raise SystemExit(f"actual rekey differs from current fixed-cull classes: tick {t}: {r}")
total=[sum(r[j] for r in rows.values()) for j in range(9)]
print(f"PASS: {len(rows)} unique paired windows; patches/nodes {total[:2]}, eligible/eligibleNodes {total[2:4]}; "
      f"admitted {total[4]}, actually built {total[5]}, fewer base constructions {total[4]-total[5]}; "
      f"0/1/2 admitted classes {total[6:]}. No speed inference.")
if a.require_reuse and total[4]<=total[5]:raise SystemExit("no actual reuse in selected windows")
