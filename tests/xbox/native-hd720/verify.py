#!/usr/bin/env python3
"""Read only exported synthetic receipts/CRT bytes. Never game data."""
import argparse,struct,hashlib
from pathlib import Path
def u32(p,n):return struct.unpack('<'+'I'*n,Path(p).read_bytes())
def main():
 p=argparse.ArgumentParser();p.add_argument('receipt');p.add_argument('failure');p.add_argument('trace');p.add_argument('--frame');p.add_argument('--crt-bus',type=lambda s:int(s,0));p.add_argument('--phase',choices=['ready','pass'],default='pass');a=p.parse_args()
 r=u32(a.receipt,42);f=u32(a.failure,8);t=u32(a.trace,64)
 if r[39]==0x4641494c:raise SystemExit(f'FAIL stage=0x{f[7]:08x}, code={f[0]} frame={f[1]} xy={f[2:4]} got={f[4]:08x} want={f[5]:08x}, receipt={r}')
 assert not any(f) and r[:2]==(0x48443732,1) and r[2]&0x20000 and r[3:10]==(1,1,1280,720,32,60,16384),r
 assert 0<r[11]<r[10]<=16384 and r[12:20]==(5120,5120,3686400,11059200,3686400,3686400,0,3),r
 assert r[40:]==(8,2),r[40:] # NV097 A8R8G8B8, Z24S8
 b=r[22:25];w=3686400
 assert b[1]==b[0]+w and b[2]==b[1]+w and b[0]%16384==0 and r[20]%4096==0 and r[21]%16384==0
 zones=sorted([(b[0],3*w),(r[20],w),(r[21],w)])
 assert all(x>0 and x+n<=64*1024*1024 for x,n in zones)
 assert all(x+n<=z for (x,n),(z,_) in zip(zones,zones[1:]))
 assert r[25] in b and r[26:35]==(8,8,7372800,7372800,6451200,2,1,5,51)
 assert r[39]=={'ready':0x48444642,'pass':0x50415353}[a.phase] and r[37:39]==((0,0) if a.phase=='ready' else (1,1))
 scan=b.index(r[25]);pics=[(scan+1)%3,(scan+2)%3];prior_cursor=None;prior_vbl=None
 for i,logical in enumerate([0,1,1,0,0,1,1,0]):
  j,slot,bus,op,pub,ret,v0,v1=t[8*i:8*i+8]
  if pics[logical]==scan:pics[logical]=next(q for q in range(3) if q not in pics and q!=scan)
  assert j==logical and slot==pics[j] and slot!=scan and bus==b[slot] and pub==ret==(op+1)%3
  assert prior_cursor is None or prior_cursor==op
  assert 0<((v1-v0)&0xffffffff)<0x80000000
  assert prior_vbl is None or ((v0-prior_vbl)&0xffffffff)<0x80000000
  prior_cursor=ret;prior_vbl=v1;scan=slot
 assert r[35]==b[scan] and r[36]==prior_vbl
 if a.frame:
  if a.crt_bus is None:raise SystemExit('capture validation needs actual contemporaneous --crt-bus value')
  assert a.crt_bus==r[35],'mapping differs from selected physical CRT at capture'
  frame=Path(a.frame).read_bytes();assert len(frame)==3686400
  # Final ordinary logical 0 retains its first full scene + partial f3/f7.
  # Render expected rects independently: far quad first, near quad second,
  # unlike the guest draw order. Test all 921600 words and row pitch.
  col=lambda k,i:[0xff172b40,0xff3861ab,0xff68a537,0xffffb91a,0xfff046a4,0xff00e4f4,0xffeeeedd][i]^(k*0x00070311)
  want=bytearray(struct.pack('<I',col(0,0))*921600)
  def box(l,t,r,b,c):
   row=struct.pack('<I',c)*(r-l)
   for y in range(t,b):want[(y*1280+l)*4:(y*1280+r)*4]=row
  box(648,181,1191,510,col(0,2));box(41,59,738,437,col(0,1))
  box(1173,703,1279,704,col(0,4));box(1279,719,1280,720,col(0,3))
  for j in range(8):box(997+2*j,553,998+2*j,622,col(0,5))
  for j in (3,7):box(184+19*j,493+3*j,215+19*j,506+3*j,col(j,6))
  assert frame==want,'raw native selected scanout differs from independently drawn full-resolution oracle'
  print(f'Captured 921600 genuine synthetic scanout samples matched; BGRA SHA-256 {hashlib.sha256(frame).hexdigest()}')
 print(f'PASS {a.phase}: native 1280x720x32@60 pitch 5120 stock64; five 3.515625-MiB surfaces, eight distinct CRT retirements, 51 rect draws/102 triangles. Memory pages before mode {r[10]}, after mode+renderer {r[11]}; no game, FPS or retail-hardware claim.')
if __name__=='__main__':main()
