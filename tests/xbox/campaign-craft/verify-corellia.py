#!/usr/bin/env python3
"""Read the isolated original Corellia hangar/flight receipts. No device, game, or asset access."""
import argparse, hashlib, math, re, struct
from pathlib import Path
PAD='5e2ba7a5dd9fed84c7cecd29f6bd02f5402dd402a82c1d210f3e4f2835b007a8'
XID=499
def need(ok,why):
    if not ok: raise ValueError(why)
def fl(x):
    v=struct.unpack('>f',bytes.fromhex(x))[0];need(math.isfinite(v),'nonfinite receipt');return v
def proof(log,pad,supervisor=None):
    pb=pad.read_bytes();need(hashlib.sha256(pb).hexdigest()==PAD,'not the original immutable 26-event Corellia input plan')
    plan=[l.split() for l in pb.decode().splitlines() if l and not l.startswith('#')]
    txt=log.read_text(errors='strict');lines=txt.splitlines()
    def rows(pat,start=-1,end=10**12):
        return [(i,m) for i,s in enumerate(lines) if start<i<end and (m:=re.fullmatch(pat,s))]
    def only(pat,start=-1,end=10**12):
        r=rows(pat,start,end);need(len(r)==1,f'expected one {pat!r} ({len(r)} in bounds)');return r[0]
    def first(pat,start=-1,end=10**12):
        r=rows(pat,start,end);need(r,f'no {pat!r} in required chronological window');return r[0]
    need(not any(s in txt for s in ('TEST PAD REPLAY decoder refusal','TEST PAD REPLAY real nonneutral input','TEST PAD REPLAY wheel timeout','TEST PAD REPLAY missing script')), 'incomplete or refused input')
    only(r'TEST PAD REPLAY synthetic events 26 enabled 1')
    ev=rows(r'TEST PAD REPLAY synthetic event (\d+) view (\S+) digital ([0-9a-f]+) A (\d+) B (\d+) pads (0x[0-9a-fA-F]+) original (0x[0-9a-fA-F]+) selected (\d+) output ([0-9a-f]+) axes (-?\d+) (-?\d+)')
    regular=[i for i in range(26) if i!=6]
    need([int(m[1]) for _,m in ev]==regular,'incomplete, reordered or repeated XID events')
    ends=rows(r'TEST PAD REPLAY event (\d+) ended(?: at observed view change)? after ([1-9]\d*) samples')
    need([int(m[1]) for _,m in ends]==regular,'incomplete, reordered or repeated delivered-event ends')
    event={int(m[1]):i for i,m in ev}; end={int(m[1]):i for i,m in ends}; pointer=None
    for rank,(i,m) in enumerate(ev):
        n=int(m[1]);v,delay,hold,d,a,b,x,y,k,w,lt,rt,lx,ly,rx,ry=plan[n]
        base=int(m[6],16)
        if pointer is None: pointer=base
        need(base and base==pointer==int(m[7],16) and int(m[8])==0,'wrong live input owner')
        need(m[2]==v and int(m[3],16)==int(d,16) and m[4]==a and m[5]==b,'delivered input differs from staged plan')
        need((int(m[9],16),int(m[10]),int(m[11]))==((1 if int(a)>32 else 0)|(2 if int(b)>32 else 0), XID if n==23 else 0,0),'wrong decoded buttons/axes')
        need(i<end[n] and (rank+1==len(ev) or end[n]<ev[rank+1][0]),'overlapping input receipt windows')
    first(r'TEST original screen cutscene:2',-1,event[0])
    first(r'TEST TITLE original state 0 screen 0 selected 0',event[0],event[1])
    j,_=first(r'TEST TITLE original state 13 screen 7 selected 0',event[5],event[7])
    for n,c in enumerate('WIMPAMI'):
        j,_=first(fr'TEST PAD REPLAY observed wheel letter {c} at length {n}',j,event[7])
    only(r'TEST PAD REPLAY wheel entered 7 observed letters',j,event[7])
    only(r'TEST original passcode result 1 progress 00000001',event[8],event[9])
    load,_=only(r'TEST pilot loaded slot 0 highest 0 rank 0 medals 0000000000 pilotflags 00000000 lives 3',event[12],event[13])
    levels=rows(r'TEST original highlighted level (\d+) mask ([a-f0-9]+)',load,event[16])
    need([m[1] for _,m in levels]==list('0123') and all(int(m[2],16)==65535 for _,m in levels), 'incorrect actual bridge choices/unlock')
    for n,(j,_) in enumerate(levels): need((load if n==0 else event[12+n])<j<event[13+n],'bridge highlight not caused by corresponding input')
    only(r'TEST original screen bridge:3',event[16],event[17])
    entry,_=only(r'TEST hangar entry level 3 default 4 mask 00000010 highest 0',event[17],event[18])
    settled=rows(r'TEST hangar settled level 3 slot (\d+) shown (\d+) label (\d+) kind (\d+) mask ([0-9a-f]+)',entry,event[21])
    need(len(settled)==3,'expected exactly three original settled selections')
    sv=[]
    for j,m in settled:
        slot,shown,label,kind=map(int,m.groups()[:4]);need(slot==shown and 0<=slot<=7 and label==kind and 0<=kind<=8 and int(m[5],16)==16,'selected label/model/availability do not agree')
        sv.append((j,slot,kind))
    sa,sb,sc=sv
    need(sa[0]<event[18]<sb[0]<event[19]<event[20]<sc[0]<event[21] and sa[1:]==sc[1:] and sa[2]==4 and sa[1]==5 and sb[1:]==(3,1),'expected ordinary right to locked neighbor and left to original speeder')
    rej=rows(r'TEST hangar select rejected level 3 state (\d+) slot (\d+) label (\d+) mask ([0-9a-f]+)')
    need(rej and all(event[19]<j<end[19] and int(m[1])==3 and int(m[2])==sb[1] and int(m[3])==sb[2] and int(m[4],16)==16 and not(16&(1<<sb[2])) for j,m in rej),'real rejected branch missing/mismatched')
    accepted,m=only(r'TEST hangar select accepted level 3 state 3 slot (\d+) label 4 kind 4 mask 00000010',event[21],end[21])
    need(int(m[1])==sa[1],'wrong accepted index')
    s5,_=first(r'TEST original screen hangar:5',accepted)
    ret,_=only(r'TEST hangar returned level 3 raw 4 installed 4',s5)
    intro,_=first(r'TEST original screen cutscene:0',ret)
    make,m=only(r'TEST original speeder created level 3 id (\d+) playerid (\d+) cvobj (\d+) vars 1 frame 1 model 1 craft 4/4 secondary 6/6',intro)
    ship=int(m[1]);need(ship!=65535 and ship==int(m[2])==int(m[3]),'not the player-owned object')
    init,m=only(r'TEST objective sample level 3 phase 0 frame 0 flags (-?\d+/-?\d+/-?\d+) counters (-?\d+/-?\d+/-?\d+/-?\d+/-?\d+) goals ([a-f0-9]+) hidden ([a-f0-9]+) events ([a-f0-9]+) mode 0 lives 3',make)
    need(int(m[4],16)&15==15 and int(m[3],16)==0,'original initial hidden-goals mask or completion differs')
    begin,_=only(r'TEST mission run enter level 3 slot 0 lives 3 continue 1',init)
    mode,_=only(r'TEST original screen mission:0',begin)
    pre,_=first(r'TEST objective sample level 3 phase 1 frame 0 .+',mode);first(r'TEST objective sample level 3 phase 2 frame 0 .+',pre)
    need('TEST mission run exit level 3' not in '\n'.join(lines[begin:end[25]+1]),'mission exited before terminal')
    controls={};expected={0,1,2,29,89}|set(range(44,61))
    for j,m in rows(r'TEST original speeder control level 3 frame (\d+) id (\d+) vars 1 turn ([0-9a-f]{8}) yaw ([0-9a-f]{8}) roll ([0-9a-f]{8})',mode,end[25]):
        fr=int(m[1]);need(fr in expected and fr not in controls and int(m[2])==ship,'unexpected/mismatched/duplicate craft control');controls[fr]=(j,*map(fl,m.groups()[2:]))
    need(list(controls)==sorted(expected),'missing, reordered or mismatched actual original ship update')
    pressed=[fr for fr,(_,axis,_,_) in controls.items() if axis!=0]
    need(len(pressed)>=2 and pressed==list(range(45,pressed[-1]+1)) and pressed[-1]<60,'one bounded turn/release not established')
    for fr in pressed:
        j,axis,_,_=controls[fr]
        need(event[23]<j<end[23] and abs(axis)==XID/1024 and axis==controls[pressed[0]][1],'wrong actual selected turn axis or press order')
    need(controls[pressed[-1]+1][0]>end[23] and controls[89][1]==0,'no return to neutral')
    # Poll -> source control -> increment & original post-frame report. Compare orientation
    # at the same frame, never steering from the ship or camera's world position.
    pat=r'TEST real mission frame (\d+) tick (\d+) level 3 mode 0 stick (-?\d+) (-?\d+) yaw ([a-f0-9]{8}) pitch ([a-f0-9]{8}) roll ([a-f0-9]{8}) pos ((?:[a-f0-9]{8} ){2}[a-f0-9]{8}) cam ((?:[a-f0-9]{8} ){2}[a-f0-9]{8})'
    pf={}
    for j,m in rows(pat,mode,end[25]):
        fr=int(m[1]);need(fr not in pf,'duplicate actual flight frame');x=int(m[3]);y=int(m[4])
        need(y==0 and x==(XID if fr-1 in pressed else 0),'wrong original post-poll stick state')
        pf[fr]=(j,int(m[2]),fl(m[5]),fl(m[7]),tuple(map(fl,m[8].split())),tuple(map(fl,m[9].split())))
    need(list(pf)==sorted(pf) and all(pf[a][1]<pf[b][1] for a,b in zip(pf,list(pf)[1:])),'reordered/non-advancing flight')
    need({1,2,3,30,pressed[0]+1,pressed[-1]+2,60,90}<=pf.keys(),'absent opening, original press/release or final frame')
    for fr in (pressed[0],pressed[-1]+1,89):
        _,_,yaw,roll=controls[fr]; j,_,py,pr,_,_=pf[fr+1];need(controls[fr][0]<j and yaw==py and roll==pr,'no same-frame ship→published pose')
    need(len({(controls[fr][2],controls[fr][3]) for fr in pressed})>=2,'no orientation change during held input')
    need(pf[30][4]!=pf[90][4] and pf[30][5]!=pf[90][5],'no advancing player and camera')
    if supervisor:
        st=supervisor.read_text(errors='replace')
        need(st.count("quit {'return': {}}")==1 and 'EXPECTED ACTUAL GUEST RECEIPT' in st and 'event 25 ended after' in st,'missing final supervisor receipt and clean quit')
    return f'Original N64 bridge 0→1→2→3; Corellia hangar rejected craft {sb[2]} in slot {sb[1]}, returned and installed snowspeeder 4 in slot {sa[1]}. Player object {ship} bound, secondary 6 configured; Corellia initial goals and update reached. Normal +LX→{XID}, turn {controls[pressed[0]][1]:+.6f}, {len(pressed)} consecutive original ship controls and return to neutral; checked title pose/camera through frame 90. No physical controller, cable deployment, mission win or save progression is inferred.'
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('log',type=Path);ap.add_argument('--plan',required=True,type=Path);ap.add_argument('--supervisor',type=Path);a=ap.parse_args()
    try:print(proof(a.log,a.plan,a.supervisor))
    except (ValueError,OSError) as e:ap.exit(1,'NOT VERIFIED: '+str(e)+'\n')

