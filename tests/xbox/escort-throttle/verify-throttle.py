#!/usr/bin/env python3
"""Normal XID replay to the original installed throttle and actual X-wing speed, without assuming trigger polarity."""
from pathlib import Path
import argparse,hashlib,math,re,struct
HERE=Path(__file__).resolve().parent
PIN='c4c804442e7aff27bd3632f33049d2836e8b9730ed04e4f704c8f5d90bbd7d03'
PACK=re.compile(r'^TEST ordinary trigger packet frame (\d+) event (\d+) lt (\d+) rt (\d+) decodedz (-?\d+) buttons ([0-9a-fA-F]+)$')
CTRL=re.compile(r'^TEST ordinary trigger control frame (\d+) map (\d+) invert (\d+) postz (-?\d+) axis ([0-9a-fA-F]{8}) buttons ([0-9a-fA-F]+)$')
XW=re.compile(r'^TEST ordinary Xwing throttle frame (\d+) axis ([0-9a-fA-F]{8}) target ([0-9a-fA-F]{8}) speed ([0-9a-fA-F]{8})/([0-9a-fA-F]{8}) foils (\d+)$')
EV=re.compile(r'^TEST PAD REPLAY synthetic event (\d+) view flight:1:(\d+) digital 0 A 0 B 0 pads (0x[0-9a-fA-F]+) original (0x[0-9a-fA-F]+) selected 0 output 0 axes 0 0$')
END=re.compile(r'^TEST PAD REPLAY event (\d+) ended after (\d+) samples$')
STAT=re.compile(r'^TEST ordinary escort controls frame (\d+) selected 0 valid 1 joyenabled 1 primary [0-9a-f]+ secondary [0-9a-f]+ filtered 0 shotcount 0 hitcount 0$')
def need(v,m):
 if not v:raise ValueError(m)
def fp(s):return struct.unpack('>f',bytes.fromhex(s))[0]
def xz(lt,rt):
 v=lt*32767//255-rt*32767//255;d=32768*512//10000
 return (v-d)*1024//(32767-d) if v>d else -((-v-d)*1024//(32768-d)) if v < -d else 0
def verify(lines,plan):
 need(hashlib.sha256(plan).hexdigest()==PIN,'not the pinned controller plan')
 need(lines and lines[0].startswith('rogue: native Xbox XBE') and sum(l.startswith('rogue: native Xbox XBE') for l in lines)==1 and lines.count('TEST PAD REPLAY synthetic events 23 enabled 1')==1,'not one title/23-event run')
 starts=[i for i,l in enumerate(lines) if l.startswith('TEST mission run enter ')]
 need(len(starts)==1 and re.fullmatch(r'TEST mission run enter level 1 slot [012] lives 3 continue 1',lines[starts[0]]),'not a unique authentic Barkhesh flight')
 prefix=lines[:starts[0]];j=0
 for k in ['TEST TITLE original state 0 screen 0 selected 0']+[f'TEST PAD REPLAY observed wheel letter {ch} at length {i}' for i,ch in enumerate('WIMPAMI')]+['TEST original passcode result 1 progress 00000001','TEST original highlighted level 1 mask 0000ffff','TEST original screen bridge:3','TEST original screen hangar:3']:
  try:j=prefix.index(k,j)+1
  except ValueError:raise ValueError('missing original title/selection: '+k) from None
 pk={};ev={};en={};co=[];w=[];st=[];ptr=None;lastfr=-1
 for i,l in enumerate(lines[starts[0]+1:],starts[0]+1):
  if l.startswith(('TEST mission run exit ','TEST original tally enter ')):break
  if (m:=PACK.fullmatch(l)) or (m:=CTRL.fullmatch(l)) or (m:=XW.fullmatch(l)):
   fr=int(m[1]);need(fr>=lastfr,'reversed packet, controller or speed chronology');lastfr=fr
   if m.re is PACK:
    n,lt,rt,z=map(int,m.groups()[1:5]);need(n in (18,20) and n not in pk and (lt,rt)==((119,0) if n==18 else (0,119)) and z==xz(lt,rt) and int(m[6],16)==0,'not sub-128 analog-only LT/RT through the title decoder')
    pk[n]=[i,fr,z]
   elif m.re is CTRL:
    map_,inv,z=map(int,m.groups()[1:4]);ax=fp(m[5]);need(map_==3 and inv in (0,1) and z in (-448,0,448) and ax==z/1024 and int(m[6],16)==0,'mapping, actual polarity/filter, or independent button changed')
    co.append([i,fr,inv,z,ax])
   else:
    ax,t,b,a=map(fp,m.groups()[1:5]);need(ax in (-0.4375,0,0.4375) and all(math.isfinite(x) and x>0 for x in (t,b,a)) and m[6]=='0','wrong active Xwing throttle/foil state')
    need(min(t,b)<=a<=max(t,b),'original speed did not move monotonically toward original target')
    w.append([i,fr,ax,t,b,a])
  elif m:=EV.fullmatch(l):
   n,fr=int(m[1]),int(m[2]);need(n==17+len(ev) and (n,fr) in enumerate((30,75,105,120,150,165),17) and int(m[3],16)==int(m[4],16)!=0 and (ptr is None or ptr==int(m[3],16)),'reordered/mixed/non-original flight packet')
   ev[n]=[i,fr];ptr=int(m[3],16)
  elif m:=END.fullmatch(l):
   n,samples=map(int,m.groups());need(n in ev and n not in en and samples>0,'missing/repeated actual delivered samples');en[n]=[i,samples]
  elif m:=STAT.fullmatch(l):st.append((i,int(m[1])))
  elif l.startswith('TEST real mission frame '):need(re.search(r' level 1 mode 0 stick 0 0 yaw [0-9a-fA-F]+ ',l),'unexpected real flight input or mode')
  elif l.startswith(('TEST ordinary escort controls','TEST ordinary trigger','TEST ordinary Xwing throttle','TEST ordinary primary object','TEST HUD escort frame','TEST PAD REPLAY synthetic event ','TEST PAD REPLAY real nonneutral input','TEST PAD REPLAY decoder refusal')):raise ValueError('other input, unparseable witness or controller interference')
 need(set(ev)==set(range(17,23)) and all(n in en for n in range(17,22)) and set(pk)=={18,20} and st and st[0][1]==0,'missing complete isolated trigger route')
 for n in range(17,22):need(ev[n][0]<en[n][0]<ev[n+1][0],'replay event not a distinct delivered interval')
 need(w and co and co[0][4]==w[0][2]==0 and len({c[2] for c in co})==1,'missing initial neutral configuration')
 ret=[]
 for n,name in ((18,'LT'),(20,'RT')):
  j,fr,raw=pk[n];begin=ev[n][0];end=en[n][0]
  need(j<begin and fr==ev[n][1],'packet does not belong to expected first event')
  cs=[c for c in co if begin<c[0]<end and c[1]==fr]
  need(len(cs)==1,'missing exact first original controller consumer')
  ci,_,inv,z,ax=cs[0];need(z==(-raw if inv else raw),'original inversion differs from decoded Z')
  steps=[q for q in w if ci<q[0]<end];need(steps and all(q[2]==ax for q in steps) and steps[0][1]==fr,'no original Xwing consumption')
  baseline=[q for q in w if q[0]<begin and q[2]==0];need(baseline,'no neutral comparison')
  ref=baseline[-1][3];want=-1 if ax<0 else 1
  target=any(want*(q[3]-ref)>1e-5 for q in steps);speed=any(want*(q[5]-q[4])>1e-5 for q in steps)
  nxt=pk[20][0] if n==18 else len(lines)
  resumed=[c for c in co if end<c[0]<nxt and c[4]==0]
  need(resumed and any(c[0]<q[0]<nxt and c[1]==q[1] and q[2]==0 for c in resumed for q in w),'no matched original neutral control/ship after trigger release')
  ret.append((name,raw,z,ax,'brake' if ax<0 else 'thrust',target,speed,min(q[3] for q in steps),max(q[3] for q in steps),en[n][1]))
 need(ret[0][3]==-ret[1][3] and co[-1][1]>=165 and w[-1][1]>=165 and co[-1][4]==w[-1][2]==0,'missing opposite analog output or final neutral')
 return ret
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--plan',type=Path,default=HERE/'barkhesh-analog-triggers.pad');p.add_argument('--require-motion',action='store_true');a=p.parse_args()
 try:
  rows=verify(a.log.read_text(errors='replace').splitlines(),a.plan.read_bytes())
  for name,decoded,post,ax,direction,target,speed,low,high,polls in rows: print(f'{name}: {polls} delivered analog polls, decoder Z {decoded}, original post-invert {post}, throttle {ax:.4f} ({direction}); original target range {low:.4f}–{high:.4f}, requested-direction target changed={target}, actual craft speed changed in that direction={speed}.')
  if a.require_motion:need(all(r[5] and r[6] for r in rows),'both source target and actual speed not demonstrated')
 except(ValueError,OSError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
