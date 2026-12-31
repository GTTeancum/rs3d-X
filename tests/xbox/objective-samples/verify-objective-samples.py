#!/usr/bin/env python3
"""Check actual original flight observations. No game data or emulator connection."""
from pathlib import Path
import argparse,re
sample=re.compile(r'^TEST objective sample level (\d+) phase (\d+) frame (\d+) flags (\d+)/(\d+)/(\d+) counters (-?\d+)/(-?\d+)/(-?\d+)/(-?\d+)/(-?\d+) goals ([\da-f]+) hidden ([\da-f]+) events ([\da-f]+) mode (\d+) lives (-?\d+)$',re.I)
marker=re.compile(r'^TEST objective (WON|LOST) level (\d+) loop (\d+) events ([\da-f]+) goals ([\da-f]+) hidden ([\da-f]+) demo (\d+) session ([\da-f]+)$',re.I)
def need(b,m):
    if not b:raise ValueError(m)
def predicate(level,won,f,c):
    if level==0:return (c[0]<3 and c[1]<9 and c[2]>=6) if won else c[0]>=3 or c[1]>=9
    if level==1:return f[0]==1 if won else c[0]>4
    if level==8:return c[1]==7 if won else f[0]==1 or c[0]==1
    if level==9:return f[0]>0 if won else c[0]>0
    if level==12:return (c[4]>0 and c[3]>2 and f[1]==1) if won else f[0]==1 or c[0]>6 or c[1]>2 or c[2]>3
    return False
def verify(lines,requested):
    need(sum(l.startswith('rogue: native Xbox XBE') for l in lines)==1 and lines[0].startswith('rogue: native Xbox XBE'),'not one chronological normal title log')
    total=0;by={};out=[];prior=None;pending=None
    for l in lines:
        s=sample.match(l)
        if s:
            need(pending is None,'missing paired original event receipt')
            level,phase,frame=map(int,s.groups()[:3]);f=list(map(int,s.groups()[3:6]));c=list(map(int,s.groups()[6:11]))
            done,hid,events=map(lambda x:int(x,16),s.groups()[11:14]);mode,lives=map(int,s.groups()[14:])
            need(level in (0,1,8,9,12) and 0<=phase<=8 and 0<=mode<=7 and all(0<=v<=255 for v in f),'unrecognized level or sample range')
            if phase==0 or prior!=level:by[level]=set()
            prior=level;total+=1;by.setdefault(level,set()).add(phase)
            if phase in (6,7):
                won=phase==6
                need(predicate(level,won,f,c),'original outcome lacks its necessary source predicate')
                need(mode==0 and (events & (8 if won else 4))!=0,'not an accepted original PLAY-mode event')
                pending=('WON' if won else 'LOST',level,mode,events,done,hid,frame,tuple(f),tuple(c),lives)
        elif m:=marker.match(l):
            if int(m[2]) not in (0,1,8,9,12):continue
            need(pending is not None,'missing matching source-predicate sample')
            kind,level,mode,events,done,hid,frame,f,c,lives=pending
            need((m[1].upper(),int(m[2]),int(m[3]),int(m[4],16),int(m[5],16),int(m[6],16),int(m[7]))==(kind,level,mode,events,done,hid,0),'mismatched original result, fields or demo')
            out.append((kind,level,frame,f,c,lives));pending=None
    need(total and pending is None,'no complete predicate observation')
    if requested:need(any(v[0]==requested for v in out),'requested actual objective event not witnessed')
    return total,by,out
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('guest_log',type=Path);p.add_argument('--require',choices=['WON','LOST']);a=p.parse_args()
    try:
        n,stages,results=verify(a.guest_log.read_text(errors='replace').splitlines(),a.require)
        print(f'{n} real samples, observed phases: {stages}.')
        for kind,lev,fr,flags,counters,lives in results:print(f'Original {kind} at level {lev} frame {fr}: flags {flags}, counters {counters}, lives {lives}.')
        if not results:print('No actual mission outcome observed.')
    except (OSError,ValueError) as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
