"""Summarize exactly sampled, complete mode-0 flight windows; do not project unsampled time."""
import argparse,json,re
from pathlib import Path
OUT=re.compile(r'TEST NV2A PROFILE tick (\d+) span (\d+) flips (\d+) submits (\d+) draws (\d+) packets (\d+) tris (\d+) (\d+)')
FRAME=re.compile(r'TEST real mission frame (\d+) tick (\d+) level (\d+) mode (\d+)')
S=re.compile(r'TEST SUBMIT SAMPLE tick (\d+) eligible/chosen/good/drop (\d+) (\d+) (\d+) (\d+) input/output/runs/packets/vertices (\d+) (\d+) (\d+) (\d+) (\d+) fences/stamps (\d+) (\d+)')
C=re.compile(r'TEST SUBMIT CLOCK tick (\d+) invalid (\d+) kernelMs (\d+) qpcHz (\d+) total (\d+) pre/state/clip/check/fence/pack/FIFO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)')
NAMES='preflight stateResolver clipStage checksReserve arenaFence packSFence driverFIFO'.split()
def rows(p,text):
 out={}
 for m in p.finditer(text):
  k,*v=map(int,m.groups())
  if k in out and out[k]!=v:raise ValueError(f'conflicting receipt at {k}')
  out[k]=v
 return out
def report(t,level=11,first=1,last=300):
 f={}
 for m in FRAME.finditer(t):
  n,k,l,mode=map(int,m.groups())
  if l==level and first<=n<=last:
   if mode or f.get(n,k)!=k:raise ValueError(f'not a unique ordinary mode-0 frame at {n}')
   f[n]=k
 if first not in f or last not in f or f[first]>=f[last]:raise ValueError('no complete requested mission interval')
 s,c,o=rows(S,t),rows(C,t),rows(OUT,t)
 selected=[(k,r) for k,r in sorted(o.items()) if f[first]<=k-r[0] and k<=f[last]]
 a=[0]*11;qty=[0]*7;prev=hz=None;raw=ms=0;ids=[];observations=[]
 for k,(span,flips,submits,outer_runs,outer_pk,outer_in,outer_out) in selected:
  if flips!=30 or (prev is not None and k-span!=prev) or k not in s or k not in c:raise ValueError(f'incomplete profile at {k}')
  prev=k;sv=s[k];iv,km,h,total,*ph=c[k]
  el,ch,gd,dr,tri_in,tri_out,runs,pk,v,fn,stamp=sv
  if iv or dr or el!=submits or ch!=gd or ch>el or runs>outer_runs or pk>outer_pk or tri_in>outer_in or tri_out>outer_out or v!=3*tri_out or sum(ph)!=total or not h or hz not in (None,h) or stamp!=2*gd+2*runs+4*pk+2*fn or (not gd and any(sv[4:]+[km,total]+ph)):raise ValueError(f'unaccepted sample at {k}')
  hz=h;raw+=total;ms+=km;a=[x+y for x,y in zip(a,sv)];qty=[x+y for x,y in zip(qty,ph)];ids.append(k);observations.append(dict(tick=k,sampled=gd,kernel_ms=km,observed_draws=runs,observed_packets=pk,vertices=v,fences=fn,stamps=stamp,raw_ticks=total,phase_ticks=dict(zip(NAMES,ph))))
 if not selected or not a[2] or not raw:raise ValueError('no successfully sampled complete flight workload')
 return dict(level=level,range=[first,last],complete_window_ticks=ids,windows=observations,eligible=a[0],sampled=a[2],observed_input_triangles=a[4],observed_output_triangles=a[5],observed_draws=a[6],observed_packets=a[7],observed_output_vertices=a[8],observed_arena_drains=a[9],qpc_reads=a[10],kernel_ms=ms,qpc_hz=hz,raw_ticks=raw,phase_ticks=dict(zip(NAMES,qty)),phase_share_percent={n:100*v/raw for n,v in zip(NAMES,qty)},note='Only observed selected submissions. Clip/stage includes loop and copy overhead; driver/FIFO includes CPU state/texture/push methods and any implicit backpressure, not isolated GPU execution. Do not project to unsampled frames, subtract clocks, infer bus traffic or physical Xbox speed.')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--level',type=int,default=11);p.add_argument('--first',type=int,default=1);p.add_argument('--last',type=int,default=300);q=p.parse_args()
 try:print(json.dumps(report(q.log.read_text(),q.level,q.first,q.last),indent=2))
 except ValueError as e:raise SystemExit(str(e))
