#!/usr/bin/env python3
"""Prepare a one-image baseline-vs-both Xbox parity fixture from public original renderer source; does not compile or run."""
from pathlib import Path
import re, sys, shlex
if len(sys.argv)!=3: raise SystemExit('usage: prepare-visibility-native.py SOURCE_ROOT OUT')
root=Path(sys.argv[1]).resolve(); out=Path(sys.argv[2]).resolve(); h=Path(__file__).resolve().parent
out.mkdir(parents=True,exist_ok=True)
both=(root/'src/bgfx_glue/modern_exec.c').read_text()
flags=('RS3D_NV2A_COMMON_PLANE_STOP','RS3D_NV2A_SKIP_EMPTY_PLANES')
for f in flags:
 if f not in both:raise SystemExit('optional source is missing: '+f)
# Only private test clones disable the opt-ins. All ordinary renderer functions
# and the issued target code use the build's own flags. No duplicated source is kept.
base=both
for f in flags:base=base.replace('defined('+f+')','0')
fnames=['ClipPoly','GpuPoly','DrawPoly','DrawQuad']
def source_fn(s,name):
 start=s.index('static void '+name+'(');end=s.index('\n}\n',start)+3;return s[start:end]
clone='\n'.join(source_fn(base,n) for n in fnames)
clone=re.sub(r'\b('+'|'.join(fnames)+r')\b',lambda m:'VisRef_'+m[0],clone)
host=(h/'modern_visibility_oracle.c').read_text(); init=host.split('int main(void){\n',1)[1].split('  s_outCount=s_drawCount=0;',1)[0]
init=init.replace('unsigned accepted[2]={0},empty[2]={0},verts[2]={0},postclip=0,declines=0;','unsigned accepted[2]={0},empty[2]={0},verts[2]={0};')
init=init.replace('if(!s_verts)return 1;','if(!s_verts)vis_fail(1u);');init=init.replace('seq<16000','seq<4096')
prep='''
#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include <hal/debug.h>
#include <windows.h>
#include "xbox/modern_clip.h"
#include "xbox/modern_state.h"
volatile uint32_t xbox_visibility_receipt[20];
static unsigned char vis_bytes[65536];
static unsigned vis_side,vis_idx,vis_size,vis_seq,vis_peak,vis_total,vis_hash=2166136261u,vis_post,vis_refusals;
static void vis_fail(unsigned why){xbox_visibility_receipt[14]=why;xbox_visibility_receipt[16]=vis_seq;xbox_visibility_receipt[17]=vis_idx;xbox_visibility_receipt[18]=vis_size;xbox_visibility_receipt[15]=0x4641494cu;debugPrint("Native visibility parity FAIL %u case %u byte %u\\n",why,vis_seq,vis_idx);for(;;)Sleep(1000);}
static void vis_wr(const void *data,unsigned bytes){if(bytes>sizeof(vis_bytes)-vis_idx)vis_fail(2);if(bytes){if(!vis_side)memcpy(vis_bytes+vis_idx,data,bytes);else if(vis_idx+bytes>vis_size||memcmp(vis_bytes+vis_idx,data,bytes))vis_fail(3);}vis_idx+=bytes;}
static void vis_word(unsigned v){vis_wr(&v,sizeof(v));}
static unsigned vis_seed=619021u;
static unsigned vis_rnd(void){vis_seed=vis_seed*1664525u+1013904223u;return vis_seed;}
static float vis_unit(unsigned n){return ((int)(vis_rnd()%(2u*n+1u))-(int)n)*(1.0f/128.0f);}
static void vis_capture(void){
 vis_word(vis_seq);vis_word(s_outCount);vis_word(s_drawCount);
 for(unsigned i=0;i<s_outCount;i++){vis_wr(&s_out[i].tl,sizeof s_out[i].tl);vis_wr(&s_out[i].row,sizeof s_out[i].row);}
 for(unsigned j=0;j<s_drawCount;j++){const ModernDraw *d=s_draws+j;vis_wr(d,sizeof *d);XboxNvState state;vis_word(xbox_ModernState(d,&state));for(unsigned k=0;k<d->count;k+=3){D3DTLVERTEX dst[XBOX_MODERN_CLIPPED_MAX];uint32_t num=0x12345678;bool ok=xbox_ModernClipTriangle(d,s_out+d->first+k,dst,&num);vis_word(ok);vis_word(num);if(!ok){vis_refusals+=!vis_side;continue;}if(num>XBOX_MODERN_CLIPPED_MAX)vis_fail(4);vis_wr(dst,num*sizeof *dst);if(!vis_side)vis_post+=num;}}
}
int xbox_visibility_parity(void){
 xbox_visibility_receipt[0]=0x56495350u;xbox_visibility_receipt[1]=sizeof(ModernVert);
#if defined(RS3D_NV2A_COMMON_PLANE_STOP)
 xbox_visibility_receipt[2]|=1u;
#endif
#if defined(RS3D_NV2A_SKIP_EMPTY_PLANES)
 xbox_visibility_receipt[2]|=2u;
#endif
'''
init=re.sub(r'\b(unit|rnd)\(',r'vis_\1(',init)
end='''
  vis_seq=seq;
  for(vis_side=0;vis_side<2;vis_side++){
   vis_idx=0;s_drawCount=s_outCount=0;
   if(n==4){if(vis_side)DrawQuad(idx,g.textured,(test>>5)&1);else VisRef_DrawQuad(idx,g.textured,(test>>5)&1);}
   else {if(vis_side)DrawPoly(idx,n,g.textured,(test>>5)&1);else VisRef_DrawPoly(idx,n,g.textured,(test>>5)&1);}
   vis_capture();
   if(!vis_side){vis_size=vis_idx;vis_total+=vis_size;if(vis_peak<vis_size)vis_peak=vis_size;for(unsigned i=0;i<vis_size;i++)vis_hash=(vis_hash^vis_bytes[i])*16777619u;}
   else if(vis_idx!=vis_size)vis_fail(5);
  }
  if(s_drawCount)accepted[fixed]++;else empty[fixed]++;verts[fixed]+=s_outCount;
  xbox_visibility_receipt[3]=seq+1;
 }
 xbox_visibility_receipt[4]=accepted[0];xbox_visibility_receipt[5]=accepted[1];xbox_visibility_receipt[6]=empty[0];xbox_visibility_receipt[7]=empty[1];xbox_visibility_receipt[8]=verts[0];xbox_visibility_receipt[9]=verts[1];xbox_visibility_receipt[10]=vis_post;xbox_visibility_receipt[11]=vis_refusals;xbox_visibility_receipt[12]=vis_peak;xbox_visibility_receipt[13]=vis_total;xbox_visibility_receipt[19]=vis_hash;
 if(!accepted[0]||!accepted[1]||!empty[0]||!empty[1]||!vis_post||!vis_total||xbox_visibility_receipt[2]!=3)vis_fail(6);
 free(s_verts);s_verts=NULL;xbox_visibility_receipt[15]=0x50415353u;debugPrint("Native visibility parity PASS: 4096 original/candidate pairs, %u exact bytes\\n",vis_total);for(;;)Sleep(1000);return 0;
}
#endif
'''
(out/'visibility-exec.c').write_text(both+'\n#if defined(NXDK) && defined(RE_MODERN_RENDERER)\n'+clone+'\n#endif\n'+prep+init+end)
main=(root/'tests/xbox/modern_dl_fixture.c').read_text(); assert main.count('int main(void)')==1
(out/'visibility-support.c').write_text(main.replace('int main(void)','int unused_dl_showcase(void)')+'\nint xbox_visibility_parity(void);\nint main(void){return xbox_visibility_parity();}\n')
s=(root/'tests/xbox/build-modern-dl-fixture.sh').read_text()
anchor='root=$(cd "$(dirname "$0")/../.." && pwd)';assert s.count(anchor)==1;s=s.replace(anchor,'root='+shlex.quote(str(root)))
s=s.replace('cp "$root/src/bgfx_glue/modern_exec.c" "$out/"','cp '+shlex.quote(str(out/'visibility-exec.c'))+' "$out/modern_exec.c"')
s=s.replace('cp "$root/tests/xbox/modern_dl_fixture.c" "$out/main.c"','cp '+shlex.quote(str(out/'visibility-support.c'))+' "$out/main.c"')
s=s.replace('renderer_flags=""','renderer_flags="-DRS3D_NV2A_COMMON_PLANE_STOP=1 -DRS3D_NV2A_SKIP_EMPTY_PLANES=1"')
s=s.replace('XBE_TITLE = Native_DL_Fixture','XBE_TITLE = Visibility_Parity').replace('modern-dl-fixture.iso','visibility-parity.iso').replace('make -C "$out" -j2','make -C "$out" -j1');(out/'build-visibility.sh').write_text(s)
print('Prepared original-vs-candidate source; no compilation or launch')
