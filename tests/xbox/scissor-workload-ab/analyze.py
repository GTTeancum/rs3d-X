"""Input JSON {receipt: 32 uint32, failure: 8 uint32, times: 16x12 uint32 (or 192 flat)}."""
import argparse,json,statistics
from pathlib import Path
order=[0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1];labels=('submission_including_backpressure','original_post_submission_fifo_and_gr_finish','end_to_end')
want=[0x53414231,216,216,168,168,213,4968,4968,7344,102,20,6144000,6144000,6144000,2,4,8,8]
def require(condition,message):
 if not condition:raise ValueError(message)
def u32(x):return type(x)is int and 0<=x<=0xffffffff
def u64(a,b):return a|(b<<32)
def analyze(payload):
 r,f,rows=payload['receipt'],payload['failure'],payload['times']
 require(len(r)==32 and all(map(u32,r)) and len(f)==8 and f==[0]*8,'malformed/incomplete receipt or nonzero native failure')
 require(r[:18]==want and r[20:]==[1]+[0]*10+[0x50415353],'native fidelity/counter gate did not pass')
 freq=u64(*r[18:20]);require(freq>0,'invalid target QPC frequency')
 if len(rows)==192 and all(map(u32,rows)):rows=[rows[i:i+12] for i in range(0,192,12)]
 require(len(rows)==16,'missing timing samples');q=[];ms=[]
 for i,row in enumerate(rows):
  require(len(row)==12 and all(map(u32,row)),'invalid timing row')
  require(row[9:]==[order[i],i,0x54494d45],'counterbalance sequence did not match')
  c=[u64(*row[k:k+2]) for k in (0,2,4)];m=row[6:9]
  require(c[0]+c[1]==c[2] and c[2]>0,'QPC phase mismatch');require(m[0]+m[1]==m[2],'independent millisecond phase mismatch');q.append(c);ms.append(m)
 def units(table,fac=1):
  avg=lambda aa:sum(aa)/len(aa)
  medians={};blocks=[]
  for j,lab in enumerate(labels):medians[lab]={a:statistics.median([table[i][j] for i,x in enumerate(order) if x==idx])*fac for idx,a in enumerate(('reference','candidate'))}
  for i in range(0,len(order),4):
   row={};
   for j,lab in enumerate(labels):
    va,vb=(avg([table[k][j] for k in range(i,i+4) if order[k]==arm])*fac for arm in (0,1));row[lab]=dict(reference=va,candidate=vb,candidate_minus_reference=vb-va)
   blocks.append(row)
  return dict(medians=medians,block_means=blocks)
 return dict(samples=16,each_arm=8,blocks=['ABBA','BAAB','ABBA','BAAB'],draws_per_trial=384,
   qualification=dict(omitted_redundant_window_groups=213,remaining_nonwindow_dwords_both=4968,each_observed_surface_pixels=6144000),
   qpc_hz=freq,qpc_ticks=units(q),qpc_scaled_ms=units(q,1000/freq),independent_kernel_tick_ms=units(ms),
   note='Matched, synthetic native submission and drain timings, not title FPS or physical Xbox performance. Paired mean differences are per four-run block, not confidence intervals; kernel milliseconds are a separate timebase.')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('json',type=Path);a=p.parse_args()
 try:print(json.dumps(analyze(json.loads(a.json.read_text())),indent=2))
 except (KeyError,TypeError,ValueError) as ex:raise SystemExit(str(ex))
