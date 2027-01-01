#!/usr/bin/env python3
"""Reconcile confined QPC display phases to the same native 30-flip windows.
Use one complete guest title log, or --first-tick/--last-tick inclusive to
select a known scene interval. Does not call a CPU wait GPU time or game FPS.
"""
import argparse, json, re, sys
from pathlib import Path

PROFILE=re.compile(r"TEST NV2A PROFILE tick (\d+) span (\d+) flips (\d+) submits (\d+) draws (\d+) packets (\d+) tris (\d+) (\d+) rejected (\d+) ms (\d+) (\d+) (\d+) (\d+)")
PHASE=re.compile(r"TEST PRESENT PHASES tick (\d+) begins/copies/queued (\d+) (\d+) (\d+) retries (\d+) ms pace/setup/beginFence/copy/endFence/queue (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)")
LABELS=("pace","setup","beginFence","copy","endFence","queue")

def verify(data,lo=0,hi=0xffffffff):
    def rows(rx,marker):
        # A cut or malformed expected row in a bound tick window is not evidence.
        found={}
        for line in data.splitlines():
            tick=re.search(re.escape(marker)+r" (\d+)",line)
            if not tick or not lo<=int(tick[1])<=hi: continue
            m=rx.search(line)
            if not m: raise ValueError(f"malformed {marker} {tick[1]}")
            row=tuple(map(int,m.groups())); k=row[0]
            if k in found:raise ValueError(f"duplicate {marker} {k} (use a canonical single-run log)")
            if any(not 0<=x<2**32 for x in row):raise ValueError(f"out-of-range row at tick {k}")
            found[k]=row
        return found
    a,b=rows(PROFILE,"TEST NV2A PROFILE tick"),rows(PHASE,"TEST PRESENT PHASES tick")
    if not a or a.keys()!=b.keys():raise ValueError(f"invalid epoch coverage; unmatched profile={sorted(a.keys()-b.keys())}, phase={sorted(b.keys()-a.keys())}, matched={len(a.keys()&b.keys())}")
    span=flips=gross=retries=0
    values=[0]*6; w=[]
    for k,v in a.items():
        q=b[k]; counts=q[1:4]; phases=q[5:]
        if v[1]<=0 or v[2]!=30 or counts!=(30,30,30):raise ValueError(f"incomplete/non-original flip epoch {k}: {v[1:3]}/{counts}")
        if 0xffffffff in phases:raise ValueError(f"unavailable or saturated QPC clock at tick {k}")
        if q[4]==0xffffffff:raise ValueError(f"queue retries saturated at tick {k}")
        span+=v[1];flips+=v[2];gross+=v[-1];retries+=q[4]
        values=[l+r for l,r in zip(values,phases)]
        w.append(dict(tick=k,span_ms=v[1],flips=v[2],gross_flip_ms=v[-1],clock_difference_ke_minus_qpc_ms=v[-1]-sum(phases),phase_ms=dict(zip(LABELS,phases)),queue_retries=q[4]))
    return dict(windows=len(w),flips=flips,span_ms=span,gross_flip_ms=gross,phase_ms=dict(zip(LABELS,values)),
        clock_difference_ke_minus_qpc_ms=gross-sum(values),phase_clock_total_ms=sum(values),qpc_to_ke_gross_ratio=(sum(values)/gross if gross else None),phase_share_within_qpc_pct=({k:100*v/sum(values) for k,v in zip(LABELS,values)} if sum(values) else {}),queue_retries=retries,window_detail=w)
def self_test():
    a="TEST NV2A PROFILE tick 50 span 1200 flips 30 submits 30 draws 4 packets 4 tris 3 3 rejected 0 ms 3 42 11 500"
    b="TEST PRESENT PHASES tick 50 begins/copies/queued 30 30 30 retries 2 ms pace/setup/beginFence/copy/endFence/queue 100 50 60 90 90 40"
    case=a+'\n'+b;c=verify(case);assert c['clock_difference_ke_minus_qpc_ms']==70 and c['queue_retries']==2
    for z in (a,b,case+'\n'+a,case+'\n'+b,case.replace('30 30 30 retries','29 30 30 retries'),case.replace('tick 50 begins','tick 51 begins'),case.replace('queue 100','queue 4294967295'),case.replace('tries 2 ms','tries 4294967295 ms'),case.replace('queue 100 50','queue BAD 50'),case.replace('span 1200','span 0')):
        try:verify(z)
        except ValueError:pass
        else:raise AssertionError('negative case passed')
    assert verify(case+'\n'+a.replace('50 span','80 span'),0,60)['flips']==30
    return "PASS 1 complete-window, 10 reject, 1 bounded-window cases"
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',nargs='?');p.add_argument('--first-tick',type=int,default=0);p.add_argument('--last-tick',type=int,default=0xffffffff);p.add_argument('--self-test',action='store_true');a=p.parse_args()
    if a.self_test:print(self_test());sys.exit()
    if not a.log:p.error("log required")
    try:print(json.dumps(verify(Path(a.log).read_text(errors="replace"),a.first_tick,a.last_tick),indent=2))
    except ValueError as e:sys.exit(str(e))
