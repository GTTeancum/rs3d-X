#!/usr/bin/env python3
"""Verify the mixed ordinary HUD route, with a separate, successful native brake/thrust calibration.
This checks rendered-UI source samples and real player controls, not a screenshot, aimed target, damage, or a win.
"""
import argparse,hashlib,re,runpy
from pathlib import Path
H=Path(__file__).resolve().parent
cal=runpy.run_path(str(H.parent/'escort-throttle/verify-throttle.py'))
shot=runpy.run_path(str(H.parent/'escort-control-audit/verify-primary-chronology.py'))
PIN={'LT':'b92425950f225632a58706806bb23d32ba6425a9ac2e0d60faf80b5f9951b471','RT':'9d486ca970293fb09f8bc84c8fcf97452d6995e6644eeed101cfdf93fadd877b'}
START=re.compile(r'^TEST HUD pilot start frame (\d+) brake lt (\d+) rt (\d+)$')
ROW=re.compile(r'^TEST HUD pilot frame (\d+) arc (\d+) alpha (\d+) span (-?\d+)/(-?\d+) radar (\d+) enabled ([01]) hostilepix (\d+) X ([01]) lt (\d+) rt (\d+) z (-?\d+) buttons ([\da-fA-F]+) totals (\d+)/(\d+)$')
RAD=re.compile(r'^TEST ordinary escort radar frame (\d+) enabled ([01]) palette CDE (\d+)/(\d+)/(\d+)$')
FAN=re.compile(r"^TEST HUD radar fan frame (\d+) eligible ([01]) hostile square (\d+) inside (\d+)$")
def need(v,m):
 if not v:raise ValueError(m)
def field(row,rad,side):
 fr,arc,al,lo,hi,rfr,en,c,x,lt,rt,z,buttons,xf,bf=row
 need(0<=al<=255 and 0<=c<=4096 and (arc==0xffffffff or 0<=fr-arc<=1),'bad HUD age, alpha, or coverage')
 if arc==0xffffffff:need((al,lo,hi)==(0,-1,-1),'absent arc carried direction')
 visible=arc!=0xffffffff and al>0 and 0<=lo<8001 and lo<hi<=lo+8002
 if rfr!=0xffffffff:need(rfr in rad and rad[rfr]==(en,c) and rfr%45==0 and fr>=rfr,'absent, stale-origin or mismatched source radar texture')
 else:need(en==c==0,'absent radar supplied coverage')
 expected_fire=visible and rfr!=0xffffffff and en and c>0 and 1<=fr-rfr<=3
 need(bool(x)==bool(expected_fire),'X not matched to sparse last-completed HUD texture/compass')
 b=bool(lt or rt);need((lt,rt)==(((119,0) if side=='LT' else (0,119)) if b else (0,0)) and z==cal['xz'](lt,rt) and buttons==4*x,'non-ordinary or wrong trigger/face packet')
 span=hi-lo
 # Both endpoints are logged by truncating to millioctants, so an exact
 # 4.0 boundary cannot be decided from a logged difference of 4000 alone.
 if not visible or span<4000:need(not b,'brake despite hidden or narrow objective arc')
 if visible and span>4000:need(b,'broad visible objective arc did not brake')
 return b
def verify(lines,cal_lines,plan,cal_plan):
 rows=cal['verify'](cal_lines,cal_plan);bs=[r for r in rows if r[4]=='brake' and r[5] and r[6]]
 need(len(bs)==1 and all(r[5] and r[6] for r in rows),'no previous genuine two-direction target and speed proof')
 side=bs[0][0];brake_post=bs[0][2];pilot_invert=int(bs[0][1]!=brake_post);need(hashlib.sha256(plan).hexdigest()==PIN[side],'wrong plan or chosen trigger was not the verified brake')
 need(lines and lines[0].startswith(shot['HEADER']) and sum(l.startswith(shot['HEADER']) for l in lines)==1 and lines.count('TEST PAD REPLAY synthetic events 20 enabled 1')==1,'not one native/20-event pilot')
 pilots=lambda xs:[m[0] for l in xs if (m:=shot['PIL'].fullmatch(l))]
 need(len(pilots(lines))==1 and pilots(lines)==pilots(cal_lines),'different starting pilot')
 starts=[(i,l) for i,l in enumerate(lines) if l.startswith('TEST mission run enter ')];need(len(starts)==1 and shot['R'].match(starts[0][1]),'not exactly one ordinary Barkhesh run')
 start=starts[0][0];shot['seq'](lines[:start],['TEST TITLE original state 0 screen 0 selected 0']+[f'TEST PAD REPLAY observed wheel letter {ch} at length {i}' for i,ch in enumerate('WIMPAMI')]+['TEST original passcode result 1 progress 00000001','TEST original highlighted level 1 mask 0000ffff','TEST original screen bridge:3','TEST original screen hangar:3'])
 began=False;rad={};fan={};prev=None;record=[];obj=[];cs=[];axis={};braked=[];last_controls=None
 for line in lines[start+1:]:
  if line.startswith('TEST mission run exit '):break
  if m:=FAN.fullmatch(line):
   f,eligible,square,inside=map(int,m.groups())
   need(f not in fan and f%45==0 and 0<=inside<=square<=4096 and (eligible or not inside),'bad or contradictory original terrain-fan coverage')
   fan[f]=(eligible,square,inside);continue
  if m:=RAD.fullmatch(line):
   f,en,c,d,e=map(int,m.groups());need(c+d+e<=4096,'impossible palette coverage')
   if f in fan:
    eligible,square,inside=fan[f];need(square==c and eligible<=en and f not in rad,'unmatched source palette/fan')
    rad[f]=(eligible,inside)
   continue
  if m:=START.fullmatch(line):
   need(not began and tuple(map(int,m.groups()[1:]))==((119,0) if side=='LT' else (0,119)),'repeated/wrong pilot brake setup');began=True;continue
  if m:=ROW.fullmatch(line):
   n=[int(v,16 if k==12 else 10) for k,v in enumerate(m.groups())];need(began,'pilot controls before real start')
   b=field(n,rad,side);fr,x=n[0],n[8];xf,bf=n[-2:]
   if prev:
    dt=fr-prev[0];need(dt>0 and int(x)<=xf-prev[-2]<=dt and int(b)<=bf-prev[-1]<=dt,'mixed/nonmonotonic input counters')
   else:need((xf,bf)==(x,b),'nonzero pilot counters before first field')
   prev=n;record.append(n);continue
  if m:=shot['C'].match(line):
   fr,port,ok,enabled=map(int,m.groups()[:4]);pr,sec,buttons=[int(v,16) for v in m.groups()[4:7]]
   need((port,ok,enabled,pr,sec)==(0,1,1,4,2) and buttons in (0,4),'other flight buttons or calibration')
   last_controls=(fr,buttons,int(m[8]),int(m[9]));cs.append(last_controls);continue
  if m:=shot['O'].match(line):
   fr,id_,bound,num,hits=map(int,m.groups());need(prev and prev[8] and prev[0]<=fr<=prev[5]+3 and last_controls and last_controls[0]<=fr and last_controls[1]==4 and 2<=id_<2048,'original shot without eligible real X/input/ID')
   if bound:obj.append((fr,id_,num,hits))
   continue
  if m:=cal['CTRL'].match(line):
   fr,am,inv,z=map(int,m.groups()[:4]);ax=cal['fp'](m[5]);need(am==3 and inv==pilot_invert and z in (0,brake_post) and ax==z/1024 and int(m[6],16) in (0,4),'wrong original mapping, inversion, analog brake, or extra button')
   axis[fr]=(z,ax);continue
  if m:=cal['XW'].match(line):
   fr=int(m[1]);ax,t,b,a=map(cal['fp'],m.groups()[1:5])
   if prev and (prev[9] or prev[10]) and prev[0]<=fr and fr in axis and ax<0:
    need(axis[fr]==(brake_post,bs[0][3]) and ax==bs[0][3] and min(t,b)<=a<=max(t,b),'unmatched original Xwing speed')
    if a<b:braked.append((fr,t,b,a))
   continue
  if line.startswith(('TEST HUD radar fan frame ','TEST HUD pilot frame ','TEST HUD pilot start ','TEST HUD pilot end ','TEST PAD REPLAY real nonneutral input','TEST PAD REPLAY decoder refusal')):raise ValueError('unparsed pilot/input trace or interference')
 need(record and fan and len(rad)==len(fan),'no matched actual terrain fan or current original HUD route');return dict(side=side,fields=record[-1][0],fire=record[-1][-2],brake=record[-1][-1],objs=obj,braked=braked,hits=max((c[-1] for c in cs),default=0))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('calibration',type=Path);p.add_argument('--plan',type=Path,required=True);p.add_argument('--cal-plan',type=Path,default=H.parent/'escort-throttle/barkhesh-analog-triggers.pad');p.add_argument('--require-actuation',action='store_true');a=p.parse_args()
 try:
  need(not a.log.samefile(a.calibration),'separate real calibration and escort attempts required')
  d=verify(a.log.read_text(errors='replace').splitlines(),a.calibration.read_text(errors='replace').splitlines(),a.plan.read_bytes(),a.cal_plan.read_bytes())
  print(f'Original visible-HUD route through logged frame {d["fields"]}: verified {d["side"]}; {d["fire"]} X-request and {d["brake"]} brake-request fields; {len(d["objs"])} bound original primaries; {len(d["braked"])} source-matched deceleration observations, original contact counter {d["hits"]}. Not a target lock, damage or win claim.')
  if a.require_actuation:need(d['objs'] and d['braked'],'both real bound primary and original actual deceleration not observed')
 except(ValueError,OSError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
