#!/usr/bin/env python3
"""Strict count reconciliation on a single untouched numeric guest log; no guessed or filled epochs."""
import argparse,json,re
from pathlib import Path
watch=re.compile(r'TEST SCISSOR DEMAND tick (\d+) draws (\d+) resets begin/blit (\d+) (\d+) set unknown/begin/blit/change/same (\d+) (\d+) (\d+) (\d+) (\d+) hit (\d+)')
profile=re.compile(r'TEST NV2A PROFILE tick (\d+) span (\d+) flips (\d+) submits (\d+) draws (\d+) packets (\d+)')
frame=re.compile(r'TEST real mission frame (\d+) tick (\d+) level (\d+) mode (\d+)')
fields=('draws','begins','blits','unknown','from_begin','from_blit','changed','same','hits')
def records(p,s):
 a={}
 for m in p.finditer(s):
  key,*v=map(int,m.groups())
  if key in a:raise ValueError(f'duplicate epoch {key}; use one canonical guest output')
  a[key]=v
 return a
def aggregate(keys,by,pf):
 a={f:0 for f in fields};pk=0
 for k in keys:
  pk+=pf[k][4]
  for n,v in zip(fields,by[k]):a[n]+=v
 sets=a['unknown']+a['from_begin']+a['from_blit']+a['changed']+a['same']
 return dict(epochs=len(keys),detail=a,original_complete_raster_sets=sets,geometry_packet_count=pk,
             qualified_fraction_of_sets=round(a['same']/sets,5) if sets else None,
             redundant_clip_fifo_dwords=34*a['same'])
def analyze(text,level,first,last):
 by=records(watch,text);pf=records(profile,text)
 if not by or by.keys()!=pf.keys():raise ValueError(f'missing per-window records ({len(by)} scissor / {len(pf)} profile)')
 for t,(draws,begin,blit,unknown,rb,rl,changed,same,hits) in by.items():
  if max(by[t])==0xffffffff:raise ValueError(f'saturated epoch {t} cannot reconcile')
  if draws!=unknown+rb+rl+changed+same+hits or pf[t][1]!=30:raise ValueError(f'unreconciled epoch {t}')
 fm={}
 for m in frame.finditer(text):
  n,t,l,mode=map(int,m.groups())
  if l!=level or not first<=n<=last:continue
  if n in fm:raise ValueError(f'duplicate level frame {n}')
  fm[n]=t
 if first not in fm or last not in fm or fm[first]>=fm[last]:raise ValueError('missing mission-frame endpoints')
 keys=sorted(t for t in by if t-pf[t][0]>=fm[first] and t<=fm[last])
 if not keys:raise ValueError('no complete 30-flip window in the requested actual game interval')
 return dict(all_windows=aggregate(sorted(by),by,pf),level=level,first=first,last=last,complete_flight=aggregate(keys,by,pf),
  complete_epoch_ticks=keys,note='Counts only: 17 methods (34 FIFO dwords) per actual full raster-state write whose previously valid window was unchanged. Original writes remain; no time, visual or retail-hardware inference.')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--level',type=int,default=11);p.add_argument('--first',type=int,default=1);p.add_argument('--last',type=int,default=300);a=p.parse_args()
 try:print(json.dumps(analyze(a.log.read_text(),a.level,a.first,a.last),indent=2))
 except ValueError as e:raise SystemExit(str(e))
