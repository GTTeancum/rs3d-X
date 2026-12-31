"""Read the existing guest text ring (or its QMP poll transcript); never runs the title."""
import argparse
import re
from pathlib import Path

SIZE=65536
poll=re.compile(rb"(?m)^log position ([^\n]+)\nmemsave \{'return': \{\}\}\nGUEST_LOG ")

def journal(data):
    # The monitor prints overlapping ring snapshots; repeated text must not
    # satisfy a later checkpoint. Recover one stream using real write offsets.
    history=bytearray()
    if not data.startswith(b'rogue: native Xbox XBE'):
        snaps=list(poll.finditer(data))
        if not snaps: raise ValueError('expected a first-boot guest log or QMP ring transcript')
        for snap in snaps:
            offsets=re.findall(rb"0x([0-9a-fA-F]+)",snap[1])
            if not offsets: raise ValueError('missing ring write count')
            n=int(offsets[-1],16);start=max(0,n-SIZE)
            image=data[snap.end():snap.end()+n-start]
            if len(image)!=n-start or n<len(history) or start>len(history):
                raise ValueError('incomplete or nonmonotonic ring capture')
            overlap=len(history)-start
            if history[start:]!=image[:overlap]: raise ValueError('overlapping guest ring snapshots disagree')
            history.extend(image[overlap:])
        data=bytes(history)
    if not data.startswith(b'rogue: native Xbox XBE') or not re.search(rb'^TEST PAD REPLAY synthetic events (?:25|27) enabled 1$',data,re.M):
        raise ValueError('this is not one cold run of the 25- or 27-event lifecycle script')
    return data.decode('utf-8','replace')

def check(log,scope):
    position=0; milestones=[]
    def take(pat):
        nonlocal position
        m=re.compile(r'^'+pat+r'\r?$',re.M).search(log,position)
        if not m:raise ValueError('not witnessed in order: '+pat)
        position=m.end();return m
    take(r'TEST TITLE original state 0 screen 0 selected 0')
    m=take(r'TEST mission run enter level 0 slot (\d+) lives 3 continue 1');slot=m[1]
    take(r'TEST original screen mission:0');take(r'TEST original screen mission:5')
    take(r'TEST original pause menu 0 row 0')
    take(r'TEST original pause menu 0 row 1')
    enter=r'TEST pause choice menu 0 row 1 text 22 action 4021 target 3'
    take(enter);take(r'TEST original pause menu 3 row 1')
    take(r'TEST pause choice menu 3 row 1 text 32 action 4021 target 0')
    take(r'TEST original pause menu 0 row 1')
    milestones.append('Abort Level default No returned focus to the same row')
    take(enter);take(r'TEST original pause menu 3 row 1');take(r'TEST original pause menu 3 row 0')
    take(r'TEST pause choice menu 3 row 0 text 31 action 4081 target 0')
    def exit(lives,result):
        m=take(rf'TEST mission run exit level 0 slot {slot} lives {lives} result {result} loop 6 flags ([0-9a-fA-F]+)')
        if not (int(m[1],16)&0x40):raise ValueError('original LOOP_EXIT flag missing')
    exit(3,0)
    take(rf'TEST original tally enter mode 2 level 0 slot {slot} lives 2 result 0')
    take(r'TEST original screen tally:3')
    take(r'TEST PAD REPLAY tally A level 0 mode 2 phase 3')
    take(r'TEST PAD REPLAY tally advanced level 0 mode 2')
    take(r'TEST original tally exit mode 2 level 0 phase 5 lives 2')
    take(rf'TEST original frontend dispatch screen 1 arg 0 level 0 slot {slot} lives 2 continue 1 result 0')
    take(r'TEST original screen bridge:2');take(r'TEST original screen bridge:3')
    milestones.append(f'Abort Level Yes -> quit fade -> results mode 2 -> bridge; pilot slot {slot}; 3 to 2 lives')
    if scope=='bridge':return milestones
    take(r'TEST original screen hangar:3')
    take(rf'TEST mission run enter level 0 slot {slot} lives 2 continue 1')
    take(r'TEST original screen mission:0')
    # The replay itself cannot emit this receipt until the actual source
    # player is active, normal, outside demo and frame is at least 30.
    fired=19 if re.search(r'^TEST PAD REPLAY synthetic events 25 enabled 1$',log,re.M) else 21
    take(rf'TEST PAD REPLAY synthetic event {fired} view flight:0:30 digital 10 A 0 B 0 .*')
    milestones.append('same pilot and level relaunched through briefing/hangar; live original frame >=30')
    if scope=='retry':return milestones
    take(r'TEST original screen mission:5');take(r'TEST original pause menu 0 row 2')
    take(r'TEST pause choice menu 0 row 2 text 23 action 4021 target 5')
    take(r'TEST original pause menu 5 row 1');take(r'TEST original pause menu 5 row 0')
    take(r'TEST pause choice menu 5 row 0 text 31 action 14001 target 0')
    exit(2,6)
    take(rf'TEST original frontend dispatch screen 2 arg 0 level 0 slot {slot} lives 2 continue 0 result 6')
    take(r'TEST TITLE original state 0 screen 0 selected 0')
    milestones.append('Abort Game Yes -> result 6 -> title; no lost life, continue cleared')
    return milestones

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path)
    parser.add_argument('--through',choices=('bridge','retry','title'),default='title')
    args=parser.parse_args()
    try:print('\n'.join(check(journal(args.log.read_bytes()),args.through)))
    except ValueError as e:parser.exit(1,'NOT VERIFIED: '+str(e)+'\n')
