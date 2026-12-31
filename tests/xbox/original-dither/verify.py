#!/usr/bin/env python3
"""Validate one completed RSD1 guest dump, never infer success from template/partial text."""
import argparse,ast,json,re,struct,sys
from pathlib import Path
MAGIC=0x52534431;PASS=0x50415353;FAIL=0x4641494c
B=1<<22;BIT=(0,1,1,1,0,0,1,0);HDR=0x40310;STEPS=(0,1,4,6,7)
def validate(r):
 def c(t,msg):
  if not t:raise ValueError(msg)
 c(len(r)==96,'incomplete receipt');c((r[0],r[1])==(MAGIC,1),'magic or ABI')
 if r[2]==FAIL:raise ValueError(f'guest reports FAIL: error={r[3]}, step={r[4]}, packets={r[10]}, registers={[hex(n) for n in r[64:72]]}')
 c(r[2]==PASS and r[3]==0,'not guest-terminal PASS')
 c(r[4]==7 and tuple(r[5:8])==(640,480,8) and r[8]>=2560 and r[8]%4==0,'dimensions / configured A8R8G8B8 / pitch')
 c(tuple(r[10:21])==(5,6,24,1,8192,0,4096,0,128,0,2048),'original, native or framebuffer counts')
 c(0<=r[21]<=2048 and r[22]==1,'gradient observations / present')
 c(tuple(r[23:27])==(0xffff0000,0xff00ffff,8192,0) and r[27]==r[21] and r[28]==384,'pre/post target evidence')
 c(tuple(r[32:40])==BIT and tuple(r[40:45])==(HDR,)*5,'original command states / packet headers')
 c(tuple(r[48:53])==(0,1,0,1,0) and tuple(r[56:61])==STEPS,'ordered native 0x310 values or unexpected write/hold')
 c(tuple((v>>22)&1 for v in r[64:72])==BIT,'fenced NV2A PGRAPH DITHERENABLE')
 c(all((v^r[64])&~B==0 for v in r[64:72]),'other PGRAPH CONTROL_0 fields changed')
 used={*range(0,9),*range(10,29),*range(32,45),*range(48,53),*range(56,61),*range(64,72)}
 c(all(not v for i,v in enumerate(r) if i not in used),'nonzero spare word')
 return {'ordered_NV097_0x0310':list(r[48:53]),'source_raw_bytes':[0,1,255,3,0,4,2,0],'fenced_PGRAPH_CTRL0':[f'{v:08x}' for v in r[64:72]],'endpoint_ARGB_pixels_each_read':8192,'equal_on_off_endpoint_pairs_each_read':4096,'middle_gradient_pair_differences':r[21],'middle_gradient_pairs':2048,'post_present_same_counts':True,'format':'A8R8G8B8','pitch':r[8]}
def read(path,addr):
 d=path.read_bytes()
 if len(d)==384:return list(struct.unpack('<96I',d))
 t=d.decode();found=[]
 def hmp(x):
  if not isinstance(x,str):return
  words=[]
  for line in x.splitlines():
   mt=re.fullmatch(r'\s*([A-Fa-f0-9]+):\s*((?:0x[0-9A-Fa-f]{1,8}(?:\s+|$))+)',line)
   if not mt:continue
   base=int(mt[1],16)
   if base==addr:words=[]
   if base!=addr+4*len(words):continue
   words.extend(int(n,16) for n in mt[2].split())
   if len(words)==96 and words[0]==MAGIC and words[2] in (FAIL,PASS):found.append(words.copy())
 for l in t.splitlines():
  data=l.strip()
  if data.startswith(('receipt ','EXACT RECEIPT ')):
   if data.startswith('EXACT RECEIPT '):
    try:
     w=ast.literal_eval(data[len('EXACT RECEIPT '):])
     if isinstance(w,list) and len(w)==96 and all(type(x) is int and 0<=x<2**32 for x in w):found.append(w)
    except (ValueError,SyntaxError):pass
    continue
   data=data[len('receipt '):]
  if data.startswith('{'):
   try:j=json.loads(data)
   except (ValueError,SyntaxError):
    try:j=ast.literal_eval(data)
    except (ValueError,SyntaxError):continue
   if isinstance(j,dict):hmp(j.get('return'))
 hmp(t)
 if not found:raise ValueError('no complete terminal 96-word RSD1 dump')
 return found[-1]
def selftest():
 # Parser tests only. No GPU or example file; this in-memory record is never delivered as evidence.
 r=[0]*96;r[:9]=[MAGIC,1,PASS,0,7,640,480,8,2560];r[10:29]=[5,6,24,1,8192,0,4096,0,128,0,2048,0,1,0xffff0000,0xff00ffff,8192,0,0,384];r[32:40]=BIT;r[40:45]=[HDR]*5;r[48:53]=[0,1,0,1,0];r[56:61]=STEPS;r[64:72]=[0x3e8701|(b<<22) for b in BIT]
 validate(r);q=r.copy();q[21]=q[27]=2048;validate(q)
 for i in range(96):
  if i==8:continue # multiple pitches are legitimate
  q=r.copy();q[i]^=1
  try:validate(q)
  except ValueError:continue
  raise AssertionError(f'mutated word accepted: {i}')
 for mask in (1,0x80,1<<31):
  q=r.copy();q[67]^=mask
  try:validate(q)
  except ValueError:continue
  raise AssertionError('non-dither state change accepted')
 q=r.copy();q[2]=FAIL
 try:validate(q)
 except ValueError:pass
 else:raise AssertionError('guest fail accepted')
 print('offline verifier self-test: 2 fabricated parser positives; 99 distinct invalid records refused (not a guest execution).')
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('capture',nargs='?',type=Path);ap.add_argument('--address',type=lambda s:int(s,0),default=0x33e1c);ap.add_argument('--self-test',action='store_true');a=ap.parse_args()
 if a.self_test:selftest()
 elif a.capture:
  try:print(json.dumps(validate(read(a.capture,a.address)),indent=2))
  except (ValueError,UnicodeError,OSError) as ex:sys.exit(str(ex))
 else:ap.error('supply real raw/QMP capture, or --self-test')
