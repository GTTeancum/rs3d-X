#!/usr/bin/env python3
"""Classify only observed original player-life origins; never infer a cause from pitch or world position."""
import argparse,math,re,struct
from pathlib import Path
h=re.compile(r'^TEST ordinary player life frame (\d+) source (accepted-hit-message|flight-collision) kind (\d+) ground (\d+) hp ([\da-fA-F]{8})/([\da-fA-F]{8}) flags ([\da-fA-F]+)/([\da-fA-F]+)$')
ss=re.compile(r'^TEST ordinary player life settled frame (\d+) flags ([\da-fA-F]+) events ([\da-fA-F]+) lives (\d+)$')
o=re.compile(r'^TEST objective sample level 1 phase (\d+) frame (\d+) flags \d+/\d+/\d+ counters -?\d+/-?\d+/-?\d+/-?\d+/-?\d+ goals [\da-fA-F]+ hidden [\da-fA-F]+ events ([\da-fA-F]+) mode (\d+) lives (\d+)$')
def need(b,s):
 if not b:raise ValueError(s)
def fp(s):return struct.unpack('>f',bytes.fromhex(s))[0]
def check(lines,strict=False):
 need(lines and lines[0].startswith('rogue: native Xbox XBE') and sum(l.startswith('rogue: native Xbox XBE') for l in lines)==1,'not a single normal Xbox title log')
 starts=[i for i,l in enumerate(lines) if l.startswith('TEST mission run enter ')]
 need(len(starts)==1 and re.fullmatch(r'TEST mission run enter level 1 slot [012] lives 3 continue 1',lines[starts[0]]),'not exactly one ordinary Barkhesh attempt with three lives')
 seq=[];settled=[];samples=[];lastfr=-1
 for i,l in enumerate(lines[starts[0]+1:],starts[0]+1):
  if l.startswith(('TEST mission run exit ','TEST original tally enter ')):break
  if m:=h.fullmatch(l):
   f=int(m[1]);kind=int(m[3]);ground=int(m[4]);a,b=map(fp,m.groups()[4:6]);fa,fb=[int(t,16) for t in m.groups()[6:]]
   need(f>=lastfr and math.isfinite(a) and math.isfinite(b) and (a!=b or fa!=fb),'unordered or unchanged life state')
   need(0<=fa<=65535 and 0<=fb<=65535 and b<=a,'invalid craft life receipt')
   need((m[2]=='flight-collision' and kind in (1,2) and ground in (0,1)) or (m[2]=='accepted-hit-message' and 0<=kind<=65535 and ground==0),'wrong original producer fields')
   # Direct state transition, not the last event before a death.
   if fa&1 and not fa&(8|16|32) and not(fb&1) and fb&(8|16):
    seq.append((i,f,m[2],kind,ground,a,b,fa,fb))
   lastfr=f
  elif m:=ss.fullmatch(l):
   f=int(m[1]);flags,events=[int(x,16) for x in m.groups()[1:3]];life=int(m[4])
   need(f>=lastfr and flags&32 and not(flags&(1|8|16)) and events&2 and 1<=life<=3,'settle not original player-died event')
   need(not settled or f>settled[-1][1],'duplicate original life settle')
   settled.append((i,f,life));lastfr=f
  elif m:=o.fullmatch(l):samples.append((i,int(m[2]),int(m[3],16),int(m[4]),int(m[5])))
  elif l.startswith('TEST ordinary player life'):raise ValueError('malformed life producer')
 prev=-1;rows=[]
 for j,f,lives in settled:
  need(any(i>j and fr==f and ev&2 and mode==0 and life==lives for i,fr,ev,mode,life in samples),'no corresponding ordinary objective snapshot of the emitted life event')
  need(any(i>j and fr==f+1 and ev==0 and mode==(1 if lives>1 else 6) and life==lives-1 for i,fr,ev,mode,life in samples),'no immediate original life decrement/respawn or exit')
  cand=[q for q in seq if prev<q[0]<j and q[1]<=f]
  need(len(cand)<=1,'more than one first transition for one life')
  rows.append((f,lives-1,cand[0][1:] if cand else None));prev=j
 if strict:need(rows and all(t[2] is not None for t in rows),'no complete direct transition for every observed settled life')
 return rows
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--require-causes',action='store_true');a=p.parse_args()
 try:
  rows=check(a.log.read_text(errors='replace').splitlines(),a.require_causes)
  print('Original settled lives (settle frame, remaining, direct cause frame/source/kind/surface/HP/flags):',rows)
  print('None/empty means no demonstrated cause, not an inference from camera attitude.')
 except (ValueError,OSError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
