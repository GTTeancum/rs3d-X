#!/usr/bin/env python3
"""Extract direct, synchronous target AI health changes from an original player primary shot.
A contact, source-id acknowledgement, zero/ignored write, crossed health threshold, and kill are not synonymous.
"""
from pathlib import Path
import argparse,re,runpy
H=Path(__file__).resolve().parent
shot=runpy.run_path(str(H.parent/'escort-control-audit/verify-primary-chronology.py'))
OPEN=re.compile(r'^TEST primary impact open frame (\d+) seq (\d+) source (\d+) target (\d+) shooter (\d+) requested (\d+) contacts (\d+)$')
HP=re.compile(r'^TEST primary impact health frame (\d+) seq (\d+) source (\d+) target (\d+) side (-?\d+) before (-?\d+) sub (-?\d+) after (-?\d+) write (\d+)$')
END=re.compile(r'^TEST primary impact close frame (\d+) seq (\d+) source (\d+) target (\d+) ack ([01]) aiwrites (\d+)$')
ARM='TEST primary impact observer armed level 1'
def need(v,m):
 if not v:raise ValueError(m)
def check(lines):
 need(lines and lines[0].startswith(shot['HEADER']) and sum(i.startswith(shot['HEADER']) for i in lines)==1,'not one genuine title log')
 starts=[i for i,l in enumerate(lines) if l.startswith('TEST mission run enter ')];need(len(starts)==1 and shot['R'].fullmatch(lines[starts[0]]),'not one ordinary Barkhesh mission')
 shot['seq'](lines[:starts[0]],['TEST TITLE original state 0 screen 0 selected 0']+[f'TEST PAD REPLAY observed wheel letter {k} at length {i}' for i,k in enumerate('WIMPAMI')]+['TEST original passcode result 1 progress 00000001','TEST original highlighted level 1 mask 0000ffff','TEST original screen bridge:3','TEST original screen hangar:3'])
 gen={};stack=[];closed=[];arm=0;prev=-1;birth=0;count=0
 for l in lines[starts[0]+1:]:
  if l.startswith('TEST mission run exit '):break
  if l==ARM:
   need(not birth and not arm,'arm did not precede first bound generation');arm=1;continue
  if m:=shot['O'].fullmatch(l):
   fr,id_,bound,seq,hits=map(int,m.groups());need(fr>=prev and seq>birth and 2<=id_<2048 and bound in (0,1),'reordered or invalid ordinary primary')
   if bound:need(arm,'bound generation without this observer');gen[id_]=seq
   birth=seq;prev=fr;continue
  m=OPEN.fullmatch(l) or HP.fullmatch(l) or END.fullmatch(l)
  if not m:
   need(not l.startswith(('TEST primary impact ','TEST ordinary primary object ','TEST PAD REPLAY real nonneutral input','TEST PAD REPLAY decoder refusal')),'unparsed impact record or controller interference');continue
  v=list(map(int,m.groups()));fr,seq,src,dst=v[:4];key=(fr,seq,src,dst)
  need(arm and fr>=prev and gen.get(src)==seq and 2<=dst<2048,'impact without matching current bound object/generation');prev=fr
  if m.re is OPEN:
   shooter,req,hits=v[4:];need(2<=shooter<2048 and shooter!=src and 0<=req<=65535 and hits>count,'invalid shooter, damage request or contact ordinal')
   count=hits;stack.append([key,req,hits,[]])
  else:
   need(stack and stack[-1][0]==key,'write/close not in its direct synchronous contact');top=stack[-1];ws=top[3]
   if m.re is HP:
    side,before,sub,after,num=v[4:]
    need(num==len(ws)+1 and all(-2**31<=i<2**31 for i in (before,sub,after)) and -32768<=side<32768 and after==(before-sub+2**31)%2**32-2**31,'not original ordered 32-bit AI subtraction')
    ws.append((side,before,sub,after,sub>0 and before>0 and after==before-sub and after<before))
   else:
    ack,n=v[4:];need(n==len(ws),'missing direct AI health write');closed.append((*top,ack));stack.pop()
 need(arm and birth and not stack,'no armed normal launch or incomplete contact');return closed
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--require-damage',action='store_true');p.add_argument('--require-enemy',action='store_true');a=p.parse_args()
 try:
  rows=check(a.log.read_text(errors='replace').splitlines());writes=[w for r in rows for w in r[3]];real=[w for w in writes if w[4]];foe=sum(w[0]==1 for w in real);friend=sum(w[0]==0 for w in real)
  print(f'{len(rows)} matched bound-player-primary probe messages; {sum(r[4] for r in rows)} clear-source acknowledgements; {len(writes)} synchronous direct target AI health writes, {len(real)} positive health decreases from living target. Side: enemy {foe}, friendly {friend}, other {len(real)-foe-friend}. {sum(w[3]<=0 for w in real)} crossed zero. No demise, mission win, or uncaptured damage claim.')
  if a.require_damage:need(real,'no direct living-target AI health decrease')
  if a.require_enemy:need(foe,'no direct original hostile AI health decrease')
 except(ValueError,OSError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
