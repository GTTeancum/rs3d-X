#!/usr/bin/env python3
"""Verify an original Barkhesh win from one chronological donor-private normal-title guest log.
No state changes, emulator access, game resources, or synthetic game results."""
from pathlib import Path
import argparse,re,runpy
HERE=Path(__file__).resolve().parent
S=runpy.run_path(str(HERE.parent/'objective-samples'/'verify-objective-samples.py'))
P=runpy.run_path(str(HERE.parent/'progress'/'verify-progress.py'))
need=P['required']
start=re.compile(r'^TEST mission run enter level (\d+) slot (\d+) lives (-?\d+) continue (\d+)$')
stop=re.compile(r'^TEST mission run exit level (\d+) slot (\d+) lives (-?\d+) result (\d+) loop (\d+) flags ([a-f0-9]+)$',re.I)
writer=re.compile(r'^TEST escort writer (path-end|path-event|actor-flags|actor-outcome) frame (\d+) flag6write ([01]) counter13writes ([012]) flag6 (\d+) counter13 (-?\d+)$')
begin=re.compile(r'^TEST original tally enter mode 0 level 1 slot (\d+) lives 3 result 1$')
end=re.compile(r'^TEST original tally exit mode 0 level 1 phase 5 lives 3$')
next_level=re.compile(r'^TEST original frontend dispatch screen 1 arg 0 level 2 slot (\d+) lives 3 continue 1 result 1$')
def positions(pattern,lines):
    return [(i,m) for i,l in enumerate(lines) if (m:=pattern.match(l))]
def verify(lines,route,require_writer,follow):
    need(lines and lines[0].startswith('rogue: native Xbox XBE') and sum(l.startswith('rogue: native Xbox XBE') for l in lines)==1,'not one chronological normal-title boot')
    # Never borrow a success marker or disk write from another flight attempt.
    attempts=positions(start,lines); matches=[]
    for n,(lo,sm) in enumerate(attempts):
        if int(sm[1])!=1:continue
        hi=attempts[n+1][0] if n+1<len(attempts) else len(lines)
        block=lines[lo:hi];exits=positions(stop,block)
        if not exits:continue
        need(len(exits)==1,'duplicate flight exit')
        k,ex=exits[0]
        if int(ex[4])!=1:continue
        slot=int(sm[2]);need(int(ex[1])==1 and int(ex[2])==slot and int(ex[5])==6 and int(ex[6],16)&0x40,'wrong original success / quit lifecycle')
        # Optional route proof: normal title and genuine bridge choice, then ordinary fighter handoff.
        if route:
            last=-1
            wheel=[f'TEST PAD REPLAY observed wheel letter {ch} at length {i}' for i,ch in enumerate('WIMPAMI')]+['TEST PAD REPLAY wheel entered 7 observed letters']
            for text in (*wheel,'TEST original passcode result 1 progress 00000001','TEST original highlighted level 0 mask 0000ffff','TEST original highlighted level 1 mask 0000ffff','TEST original screen bridge:3','TEST original screen hangar:3'):
                last=next((i for i in range(last+1,lo) if lines[i]==text),-1)
                need(last!=-1,'did not witness original title wheel, level selector and hangar in order')
        # Do not confuse a scripted pause abort or a competing simultaneous loss with a win.
        mission=block[:k];nfields,_,events=S['verify']([lines[0]]+mission,'WON')
        relevant=[e for e in events if e[1]==1 and e[0]=='WON']
        need(relevant and not any(e[1]==1 and e[0]=='LOST' for e in events),'absent or competing original Barkhesh game objective')
        marker=next(i for i,l in enumerate(mission) if (m:=S['marker'].match(l)) and m[1]=='WON' and m[2]=='1')
        wins=[m for _,m in positions(writer,mission[:marker]) if m[3]=='1']
        attributed=wins[-1] if wins and wins[-1][5]=='1' and int(wins[-1][2])<=relevant[0][2] else None
        # These families are not exhaustive. Absence means no writer attribution, not permission to guess.
        if require_writer:need(attributed,'no tracked writer set flag6 prior to actual win')
        # Disk decisions are made before the actual tally UI opens, inside this same flight window.
        b=positions(begin,block[k+1:]);need(len(b)==1 and int(b[0][1][1])==slot,'no actual original success tally, life reset, and same slot')
        rows=P['inspect'](block[:k+1+b[0][0]+1])
        matching=[r for r in rows if r[0].startswith(f'Level 1, pilot {slot}: objective WON;')]
        need(len(matching)==1,'missing unambiguous original medal/disk decision in same attempt')
        e=positions(end,block[k+1+b[0][0]+1:])
        if follow:
            need(len(e)==1,'no original success tally phase5 exit')
            off=k+1+b[0][0]+1+e[0][0]+1
            need(any(int(m[1])==slot for _,m in positions(next_level,block[off:])),'next original bridge level two was not observed after results')
        matches.append((slot,nfields,relevant[0][2],None if not attributed else (attributed[1],attributed[2]),matching[0]))
    need(len(matches)==1,'expected one fully witnessed genuine successful Barkhesh flight')
    return matches[0]
if __name__=='__main__':
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('guest_log',type=Path);a.add_argument('--route',action='store_true');a.add_argument('--require-writer',action='store_true');a.add_argument('--next-bridge',action='store_true');a.add_argument('--cold-reload',type=Path);args=a.parse_args()
    try:
        slot,n,frame,w,row=verify(P['read'](args.guest_log),args.route,args.require_writer,args.next_bridge)
        if args.cold_reload:
            need(not args.guest_log.samefile(args.cold_reload) and args.guest_log.read_bytes()!=args.cold_reload.read_bytes(),'two distinct chronological cold boots are required')
            P['reload'](P['read'](args.cold_reload),row[1])
        print(f'Original Barkhesh win frame {frame}; {n} original flight samples; actual result1 then success tally. '+(f'Observed flag6 writer family {w[0]} at frame {w[1]}.' if w else 'Flag6 writer not attributed.'))
        print(row[0]+('. Separate cold pilot reload matched.' if args.cold_reload else '.'))
    except (ValueError,OSError) as x:a.exit(1,'NOT VERIFIED: '+str(x)+'\n')
