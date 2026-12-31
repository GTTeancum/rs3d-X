#!/usr/bin/env python3
"""Verify a single native Xbox title trace of the exact ordinary X-only replay.
The pad source is synthetic; the game, input dispatch, counts and bound objects must be guest observations.
No emulation, title execution or guest-state manipulation is performed here.
"""
from pathlib import Path
import argparse, hashlib, re

HERE=Path(__file__).resolve().parent
PLAN='ef03c5610f70b194b4958980066f280412cf286adcf176b76ba1298d4006a272'
HEADER='rogue: native Xbox XBE'
C=re.compile(r'^TEST ordinary escort controls frame (\d+) selected (\d+) valid (-?\d+) joyenabled (\d+) primary ([\da-fA-F]+) secondary ([\da-fA-F]+) filtered ([\da-fA-F]+) shotcount (\d+) hitcount (\d+)$')
O=re.compile(r'^TEST ordinary primary object frame (\d+) id (\d+) bound ([01]) shotcount (\d+) hitcount (\d+)$')
EV=re.compile(r'^TEST PAD REPLAY synthetic event (\d+) view flight:1:(\d+) digital ([\da-fA-F]+) A (\d+) B (\d+) pads (0x[\da-fA-F]+) original (0x[\da-fA-F]+) selected (\d+) output ([\da-fA-F]+) axes (-?\d+) (-?\d+)$')
END=re.compile(r'^TEST PAD REPLAY event (\d+) ended after (\d+) samples$')
P=re.compile(r'^TEST real mission frame (\d+) tick (\d+) level (\d+) mode (\d+) stick (-?\d+) (-?\d+) yaw [\da-f]+ pitch [\da-f]+ roll [\da-f]+ pos [\da-f]+ [\da-f]+ [\da-f]+ cam [\da-f]+ [\da-f]+ [\da-f]+$')
R=re.compile(r'^TEST mission run enter level 1 slot (\d+) lives 3 continue 1$')
PIL=re.compile(r'^TEST pilot loaded slot (\d+) highest \d+ rank \d+ medals [\da-fA-F]{10} pilotflags [\da-fA-F]+ lives 3$')
def need(v,m):
 if not v: raise ValueError(m)
def seq(lines,markers):
 cur=0
 for mark in markers:
  try:cur=lines.index(mark,cur)+1
  except ValueError:raise ValueError('missing ordered genuine title route: '+mark) from None
def verify(lines,plan):
 need(hashlib.sha256(plan).hexdigest()==PLAN,'not pinned X-only plan')
 need(lines and lines[0].startswith(HEADER) and sum(l.startswith(HEADER) for l in lines)==1,'not one native Xbox title launch')
 need(lines.count('TEST PAD REPLAY synthetic events 20 enabled 1')==1, 'wrong replay size')
 need(not any(any(s in l for s in ('real nonneutral input; disabled','REPLAY decoder refusal','missing script; disabled','wheel timeout','FATAL ERROR','Assertion failed')) for l in lines),'refused input, assertion or real pad interference')
 starts=[(i,m) for i,s in enumerate(lines) if s.startswith('TEST mission run enter ') and (m:=R.fullmatch(s))]
 need(len(starts)==1 and sum(s.startswith('TEST mission run enter ') for s in lines)==1,'not exactly one ordinary Barkhesh mission')
 start,sm=starts[0];slot=int(sm[1]);pre=lines[:start];load=[m for s in pre if (m:=PIL.match(s))]
 need(len(load)==1 and int(load[0][1])==slot and 0<=slot<3,'missing matching pilot')
 seq(pre,['TEST original screen cutscene:2','TEST TITLE original state 0 screen 0 selected 0','TEST TITLE original state 13 screen 7 selected 0']+['TEST PAD REPLAY observed wheel letter '+ch+' at length '+str(i) for i,ch in enumerate('WIMPAMI')]+['TEST PAD REPLAY wheel entered 7 observed letters','TEST original passcode result 1 progress 00000001',load[0][0],'TEST original highlighted level 0 mask 0000ffff','TEST original highlighted level 1 mask 0000ffff','TEST original screen bridge:3','TEST original screen hangar:3'])
 evs={};ends={};ctrl=[];objs=[];pads=[];lastfr=-1;lastshots=lasthits=0;lastobjshot=0;ptr=None
 for i,s in enumerate(lines[start+1:],start+1):
  if s.startswith(('TEST mission run exit ','TEST original tally enter ')):break
  if s.startswith('TEST HUD escort frame '):raise ValueError('HUD steering enabled on X-only route')
  if m:=P.match(s):
   f,t,lv,mo,x,y=map(int,m.groups())
   need(lv==1 and mo==0 and (x,y)==(0,0) and (not pads or (f>pads[-1][1] and t>=pads[-1][2])),'nonneutral axes, mode change or out-of-order player frames')
   pads.append((i,f,t)); continue
  if m:=EV.match(s):
   n,f=int(m[1]),int(m[2]); need((n,f) in ((17,30),(18,90),(19,150)) and n not in evs and len(evs)==n-17,'mixed/reordered flight replay')
   need(pads and pads[-1][1]>=f and all(int(m[k],16 if k in (3,9) else 10)==v for k,v in ((3,0),(4,0),(5,0),(8,0),(9,4 if n==18 else 0),(10,0),(11,0))),'XID replay output, view frame or selected socket mismatch')
   need(int(m[6],16)==int(m[7],16)!=0 and (ptr is None or ptr==int(m[7],16)),'original selected input buffer mismatch')
   ptr=int(m[7],16);evs[n]=i;continue
  if s.startswith('TEST PAD REPLAY synthetic event '):raise ValueError('unexpected/unparseable flight event')
  if m:=END.match(s):
   n,count=map(int,m.groups())
   if n<17:continue
   need(n in evs and n not in ends and count>0,'missing or duplicated decoded replay samples')
   ends[n]=(i,count);continue
  if (m:=C.match(s)) or (m:=O.match(s)):
   f=int(m[1]); shot,hit=map(int,m.groups()[-2:])
   need(f>=lastfr and shot>=lastshots and hit>=lasthits,'reversed control/shot/object/hit chronology')
   if m.re is C:
    selected,valid,enabled=map(int,m.groups()[1:4]);pr,sec,bits=[int(v,16) for v in m.groups()[4:7]]
    need((selected,valid,enabled,pr,sec)==(0,1,1,4,2) and bits in (0,4),'installed bindings/validity/filter mismatch')
    need(not bits or (18 in evs and 18 not in ends and f>=90),'X outside single replay pulse')
    if not ctrl:need(f<=30 and (bits,shot,hit)==(0,0,0),'no early zero baseline')
    ctrl.append((i,f,bits,shot,hit))
   else:
    ident,bound=int(m[2]),int(m[3])
    need(ctrl and 18 in evs and ctrl[-1][2]==4 and 2<=ident<2048 and shot>lastobjshot,'object without preceding original X, matching shot increment or valid ID')
    objs.append((i,f,ident,bound,shot,hit));lastobjshot=shot
   if shot>lastshots:need(any(bits==4 for _,_,bits,_,_ in ctrl),'shot counter change before filtered X')
   if hit>lasthits:need(shot>0,'original hit counter change before a player request')
   lastfr,lastshots,lasthits=f,shot,hit;continue
  if s.startswith(('TEST ordinary escort controls','TEST ordinary primary object','TEST real mission frame ')):raise ValueError('malformed critical marker')
 need(evs.keys()>={17,18,19} and ends.keys()>={17,18} and evs[17]<ends[17][0]<evs[18]<ends[18][0]<evs[19], 'no completed ordered neutral/X pulse and final neutral packet')
 need(any(f==90 for _,f,_ in pads) and any(f>=150 for _,f,_ in pads),'missing ordinary 90/150 flight frames')
 need(ctrl and ctrl[-1][1]>=150 and ctrl[-1][2]==0 and ctrl[-1][0]>ends[18][0],'missing final neutral original sample')
 if 19 in evs:need(ends[18][0]<evs[19], 'neutral checkpoint preceded X release')
 press=[(i,f) for i,f,bits,_,_ in ctrl if bits]
 bound=[(f,ident,shot) for _,f,ident,b,shot,h in objs if b]
 need(all(any(x[0] < i for x in press) for i,*rest in objs),'object predates original filtered X')
 return dict(xid_polls=ends[18][1],filtered_frames=[f for _,f in press],shots=lastshots,objects=bound,unbound=[o[1:3] for o in objs if not o[3]],hits=lasthits,final=ctrl[-1],slot=slot)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--plan',type=Path,default=HERE/'barkhesh-primary-x.pad');p.add_argument('--require',choices=('input','filtered','shot','object'),default='input');a=p.parse_args()
 try:
  d=verify(a.log.read_text(errors='replace').splitlines(),a.plan.read_bytes())
  print(f"Guest ordinary mission 1, pilot {d['slot']}: XID X polls {d['xid_polls']}; original filtered-X observed frames {d['filtered_frames']}; accepted player shot requests {d['shots']}; bound primary objects (frame, id, shot sequence) {d['objects']}; unbound {d['unbound']}; original hit-counter {d['hits']}; neutral through control frame {d['final'][1]}.")
  print('A player hit-counter change is an original contact probe, not target acknowledgement, damage, rasterization, objective completion or a medal.')
  need({'input':True,'filtered':bool(d['filtered_frames']),'shot':d['shots']>0,'object':bool(d['objects'])}[a.require],'required evidence tier not reached: '+a.require)
 except (ValueError,OSError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
if __name__=='__main__':main()
