#!/usr/bin/env python3
"""Read one chronological guest log. Objective, award, and published disk proof are distinct."""
import argparse
import re
from pathlib import Path

before=re.compile(r'^TEST tally before level (\d+) mode (\d+) slot (\d+) highest (\d+) grade (\d+) rank (\d+) pilotflags ([a-fA-F0-9]+)$')
after =re.compile(r'^TEST tally after level (\d+) mode (\d+) slot (\d+) highest (\d+) grade (\d+) rank (\d+) pilotflags ([a-fA-F0-9]+)$')
disk=re.compile(r'^TEST pilot disk equal (\d+) slot (\d+) mask ([a-fA-F0-9]+) current (\d+) highest (\d+) rank (\d+) medals ([a-fA-F0-9]{10}) pilotflags ([a-fA-F0-9]+)$')
cmp=re.compile(r'^TEST medal comparison time (\d+)/(\d+) score (\d+)/(\d+) pct (\d+)/(\d+) lives (\d+)/(\d+) other (\d+)/(\d+) mask ([a-fA-F0-9]+)$')
earned=re.compile(r'^TEST winning result level (\d+) oldgrade (\d+) earned (\d+)$')
goal=re.compile(r'^TEST objective (WON|LOST) level (\d+) loop (\d+) events ([a-fA-F0-9]+) goals ([a-fA-F0-9]+) hidden ([a-fA-F0-9]+) demo (\d+) session ([a-fA-F0-9]+)$')
loaded=re.compile(r'^TEST pilot loaded slot (\d+) highest (\d+) rank (\d+) medals ([a-fA-F0-9]{10}) pilotflags ([a-fA-F0-9]+) lives (\d+)$')

def diskmember(bs,level):return bs[level//4]>>(2*(level%4))&3
def rank(bs):return min(sum((0,1,2,4)[diskmember(bs,i)] for i in range(19))//4,15)
def pilotunlocks(before,level,mode,bs):
    # The win-specific level rewards and the 16-main/3-bonus medal tiers
    # are different original operations. The latter OR in existing progress
    # on every tally; never silently remove a previously earned/picked-up bit.
    bonus=0
    if mode==0:bonus={4:0x2000,9:0x0800}.get(level,0)
    g=[diskmember(bs,i) for i in range(19)]
    for group,base in ((g[:16],0x200000),(g[16:],0x040000)):
        for minimum in (1,2,3):
            if min(group)>=minimum:bonus|=base<<(minimum-1)
    return (before|bonus)&0xfffc00
def required(check,note):
    if not check:raise ValueError(note)
def read(path):
    b=path.read_bytes()
    required(b.startswith(b'rogue: native Xbox XBE') and b.count(b'rogue: native Xbox XBE')==1,'supply one complete chronological cold-log file, not repeated snapshots')
    return b.decode('utf-8','replace').splitlines()
def inspect(lines):
    events=[];pending=None;rows=[];award=None;published=None;checks=[]
    for line in lines:
        if m:=goal.match(line):
            events.append(m);continue
        if m:=before.match(line):
            required(pending is None,'two unfinished tallies')
            pending=m;checks=[];published=award=None;continue
        if not pending:continue
        if m:=cmp.match(line):
            v=list(map(int,m.groups()[:-1]));flags=(v[0]<=v[1])
            for j in range(1,5):flags|=(v[2*j]>=v[2*j+1])<<j
            required(int(m[11],16)==flags,'original comparison fields do not match five-bit receipt')
            checks.append(flags);continue
        if m:=earned.match(line):
            level,old,g=map(int,m.groups())
            required(int(pending[1])==level and int(pending[2])==0 and int(pending[5])==old and g<=3,'award lacks matching success tally')
            if level!=16:
                expected=4-len(checks) if checks and checks[-1]==31 else 0
                required(1<=len(checks)<=3 and all(n!=31 for n in checks[:-1]) and (checks[-1]==31 or len(checks)==3) and g==expected,'wrong descending medal proof')
            award=g;continue
        if m:=disk.match(line):
            required(published is None,'multiple pilot writes inside one expected tally')
            published=m;continue
        if m:=after.match(line):
            level,mode,slot,highest,newgrade,r=map(int,m.groups()[:6])
            required(pending.groups()[:4]==m.groups()[:4] and published is not None,'unmatched tally begin/end or no exact disk readback')
            oldgrade=int(pending[5]); required(0<=level<19 and newgrade<=3,'invalid level/grade')
            size,oslot,mask,cur,dhi,dr,med,flag=published.groups(); bs=bytes.fromhex(med)
            required(int(size)==1044 and int(oslot)==slot==int(cur) and (int(mask,16)&(1<<slot)) and int(dhi)==min(highest,16) and int(dr)==r==rank(bs) and flag.lower()==m[7].lower() and diskmember(bs,level)==newgrade,'disk slot/rank/flags/grade mismatch')
            oldflags=int(pending[7],16); newflags=int(flag,16)
            required(pilotunlocks(oldflags,level,mode,bs)==newflags,'stored tier/ordinary-level unlocks differ from original awards')
            if mode==0:
                gs=[e for e in events if e[1]=='WON' and int(e[2])==level and int(e[3])==0 and (int(e[4],16)&8) and int(e[7])==0]
                required(gs and award is not None and newgrade==max(oldgrade,award),'no genuine non-demo objective and matching best-grade decision')
                detail=f'objective WON; old {oldgrade}, earned {award}, stored {newgrade}; session flags {gs[-1][8]}'
            else:
                required(award is None and newgrade==oldgrade,'non-success tally must not award a grade')
                detail=f'non-success mode {mode}; original grade {oldgrade} retained'
            rows.append((f'Level {level}, pilot {slot}: {detail}; highest {highest}, rank {r}, newly set pilot flags 0x{(newflags & ~oldflags):06x}, 1044 disk bytes match',published.groups()))
            pending=None;events.clear();continue
    required(rows,'no completed source-to-disk witness')
    return rows
def reload(lines,last):
    means='Xbox console save: loaded'
    required(lines.count(means)==1,'next cold boot has no unique original console-save load')
    later=lines[lines.index(means)+1:]
    _,slot,_,_,high,rank_,med,flags=last
    # A matching read after a new save would not prove persistence across boots.
    firstwrite=next((i for i,line in enumerate(later) if disk.match(line) or line.startswith('Xbox console save committed mask ')),len(later))
    scoped=later[:firstwrite]
    required(any(m and m.groups()==(slot,high,rank_,med,flags,'3') for l in scoped for m in [loaded.match(l)]),'no matching pilot load before any new save')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('guest_log',type=Path);p.add_argument('--new-boot-log',type=Path);a=p.parse_args()
    try:
        rows=inspect(read(a.guest_log))
        if a.new_boot_log:
            required(not a.guest_log.samefile(a.new_boot_log) and a.guest_log.read_bytes()!=a.new_boot_log.read_bytes(),'distinct boot transcripts required')
            reload(read(a.new_boot_log),rows[-1][1])
        for s,_ in rows:print(s)
        if a.new_boot_log:print('Separate cold boot and selected pilot fields also match.')
    except ValueError as e:p.exit(1,'NOT VERIFIED: '+str(e)+'\n')
