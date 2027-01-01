"""Exercise the real source setter with a private packet-model sink; not a GPU test."""
from pathlib import Path
import os,re,subprocess,sys,tempfile
src=Path(__file__).resolve().parents[3];base=Path(os.getenv('RS3D_TEST_BASE_TREE',src));sdk=Path(os.environ['NXDK_DIR'])
z=(src/'src/xbox/nv2a_draw.c').read_text()
body=re.findall(r'(?ms)^static void set_state\(const XboxNvState \*s\)\n\{\n.*?^\}',z)
assert len(body)==1
head=(base/'src/xbox/nv2a_draw.h').read_text()
types=head[head.index('typedef enum XboxNvColorSource'):head.index('// 640x480 stock-memory target.')]
prefix='''
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "pbkit/nv_regs.h"
#include "xbox/draw_key_equal.h"
#define NXDK 1
#define RS3D_NV2A_STATE_CACHE 1
'''+types+'''
static uint32_t a[128],b[128],*buf;static unsigned used,opens,closes;
static uint32_t *pb_begin(void){++opens;return buf;}
static void pb_end(uint32_t *p){used=p-buf;assert(used<=128);++closes;}
static uint32_t *pb_push1(uint32_t *p,uint32_t h,uint32_t v){assert(p>=buf && p+2<=buf+128);*p++=0x40000u|h;*p++=v;return p;}
static bool draw_state_valid;
static XboxNvState previous_state;
'''
main=r'''
int main(void){
 unsigned cases=0,saved=0;const uint16_t rect[]={280,271,274,121};
 for(unsigned c=0;c<3;c++)for(unsigned dep=0;dep<3;dep++)for(unsigned bl=0;bl<3;bl++)
 for(unsigned mask=0;mask<16;mask++)for(unsigned at=0;at<2;at++)for(unsigned z=0;z<2;z++)for(unsigned d=0;d<2;d++){
  XboxNvState s={.cull=c,.depth=dep,.blend=bl,.rgba_write_mask=mask,.alpha_test=at,.depth_write=z};
  memcpy(s.scissor,rect,8);
#if defined(RS3D_NV2A_ORIGINAL_DITHER)
  s.original_dither=d;
#else
  (void)d;
#endif
  for(unsigned valid=0;valid<=1;valid++)for(unsigned which=0;which<=8;which++){
   draw_state_valid=valid;previous_state=s;
   if(which)((unsigned char*)previous_state.scissor)[which-1]^=1;
   opens=closes=0;buf=a;ref(&s);unsigned n=used;
   assert(n>=34&&n<=128&&a[n-34]==(0x40000u|NV097_SET_WINDOW_CLIP_TYPE)&&a[n-33]==0);
   buf=b;opt(&s);unsigned m=used;assert(opens==2&&closes==2);
   unsigned omit=valid&&which==0?34:0;assert(n==m+omit&&!memcmp(a,b,m*4));
   const uint32_t h=((uint32_t)(rect[0]+rect[2]-1)<<16)|rect[0],v=((uint32_t)(rect[1]+rect[3]-1)<<16)|rect[1];
   for(unsigned i=0;i<8;++i){unsigned k=n-32+4*i;
    assert(a[k]==(0x40000u|(NV097_SET_WINDOW_CLIP_HORIZONTAL+i*4))&&a[k+1]==h&&
           a[k+2]==(0x40000u|(NV097_SET_WINDOW_CLIP_VERTICAL+i*4))&&a[k+3]==v);}
   saved+=omit;++cases;
  }
 }
 assert(cases&&saved);printf("PASS %u actual-setter reference/candidate pairs; %u omitted words, all 8 individual differing bytes and invalid-before-first preserve complete sequence.\n",cases,saved);
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);c=p/'host.c'
 c.write_text(prefix+body[0].replace('void set_state', 'void ref')+'\n#define RS3D_NV2A_REUSE_RASTER_SCISSOR 1\n'+body[0].replace('void set_state','void opt')+main)
 for flags in ([],['-DRS3D_NV2A_ORIGINAL_DITHER=1']):
  subprocess.run([os.getenv('CC','clang'),'-std=c11','-O2','-Wall','-Wextra','-Werror',*flags,'-I'+str(base/'src'),'-I'+str(sdk/'lib'),str(c),'-o',str(p/'model')],check=True)
  subprocess.run([str(p/'model')],check=True)
