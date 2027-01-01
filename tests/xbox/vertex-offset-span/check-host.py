"""Compile donor-free differential against the actual reference/candidate C emitters."""
from pathlib import Path
import os,sys,tempfile,subprocess,re
root=Path(__file__).resolve().parents[3];base=Path(os.environ.get('RS3D_TEST_BASE_TREE',root));z=(root/'src/xbox/nv2a_draw.c').read_text()
def body(tok):
 a=z.index(tok);b=z.index('\n}',a)+2;return z[a:b]
actual=body('static uint32_t *attribute_packet(')+'\n'+body('static inline bool emit_known_vertex_offsets(')
source=r'''
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "xbox/vertex_offset_span.h"
#define RS3D_NV2A_STATE_CACHE 1
#define RS3D_NV2A_ARENA_DMA 1
#define NV097_SET_VERTEX_DATA_ARRAY_FORMAT 0x1760u
#define NV097_SET_VERTEX_DATA_ARRAY_OFFSET 0x1720u
#if LAYOUT==32
typedef struct NativeVertex {float position[4];uint32_t color;float tex[2];uint32_t fog;}NativeVertex;
#elif LAYOUT==40
typedef struct NativeVertex {float position[4];uint32_t color;float tex[4];uint32_t fog;}NativeVertex;
#else
typedef struct NativeVertex {float position[4],color[4],tex[4],fog[4];}NativeVertex;
#endif
_Static_assert(sizeof(NativeVertex)==LAYOUT,"test layout");
static bool vertex_format_valid;static XboxVertexDmaWindow vertex_dma;static unsigned physCount;
static uintptr_t mapStart;static uint32_t mapBus;
static uint32_t model(const void*p){return mapBus+(uint32_t)((uintptr_t)p-mapStart);}
static uint32_t physical(const void*p){++physCount;return model(p);}
static uint32_t *pb_push1(uint32_t*p,unsigned m,uint32_t a){p[0]=0x40000u|m;p[1]=a;return p+2;}
@EMITTER@
static unsigned cases,eligible,rejected,lookups,partial,aliases,overflow;
#define T(e) do { if(!(e)){fprintf(stderr,"LAYOUT %u line %u\n",LAYOUT,__LINE__);exit(1);} }while(0)
static uint32_t *old(uint32_t*p,NativeVertex*v){
 p=attribute_packet(p,0,4,2,v->position);p=attribute_packet(p,3,4,LAYOUT==64?2:0,&v->color);
 p=attribute_packet(p,4,4,LAYOUT==64?2:0,&v->fog);return attribute_packet(p,9,LAYOUT==32?2:4,2,v->tex);
}
static void attempt(NativeVertex *v){
 uint32_t a[19],b[19];memset(a,0xa3,sizeof a);memcpy(b,a,sizeof a);
 physCount=0;uint32_t*endA=old(a+1,v);unsigned ca=physCount;physCount=0;uint32_t*p=b+1;
 bool fast=emit_known_vertex_offsets(&p,v);if(!fast)p=old(p,v);unsigned cb=physCount;
 uint32_t prev=0x1720fd41;bool span=xbox_VertexDmaSpan(&vertex_dma,v,sizeof *v,&prev);
 T(fast==(span&&vertex_format_valid));T(span?prev==model(v):prev==0x1720fd41);
 T(endA-a==p-b&&p-b==(vertex_format_valid?9:17)&&!memcmp(a,b,sizeof a));T(ca==cb);lookups+=cb;
 if(fast){T(cb==0);++eligible;}else{++rejected;if(cb!=0&&cb!=4)++partial;}
 ++cases;
}
static void refuse(const void*p,unsigned n){uint32_t out=0xfee1ac22u;T(!xbox_VertexDmaSpan(&vertex_dma,p,n,&out)&&out==0xfee1ac22u);++overflow;}
int main(void){
 static NativeVertex data[12],alias[12];mapStart=(uintptr_t)data;mapBus=0x200000;
 for(unsigned i=0;i<12;++i)for(unsigned valid=0;valid<2;++valid){
  vertex_format_valid=valid;T(xbox_VertexDmaOpen(&vertex_dma,data,sizeof data,0x03ffb000,model));attempt(data+i);
  // Same-size unrelated virtual storage and a physically aliased aperture
  // (represented by the fake kernel, never by the previously retained window).
  uint32_t hold=mapBus;uintptr_t s=mapStart;mapStart=(uintptr_t)alias;attempt(alias+i);++aliases;mapStart=s;mapBus=hold;
  vertex_dma=(XboxVertexDmaWindow){0};attempt(data+i);
  for(unsigned lo=0;lo<=LAYOUT+1;++lo)for(unsigned n=0;n<=LAYOUT+1;++n){
   uintptr_t first=(uintptr_t)(data+i)+lo;
   if(n)T(xbox_VertexDmaOpen(&vertex_dma,(void*)first,n,0x03ffb000,model));else vertex_dma=(XboxVertexDmaWindow){0};
   attempt(data+i);
  }
 }
 uint32_t out=0x112233;mapStart=UINTPTR_MAX-7;mapBus=UINT32_MAX-7;
 T(xbox_VertexDmaOpen(&vertex_dma,(void*)mapStart,8,UINT32_MAX,model));T(xbox_VertexDmaSpan(&vertex_dma,(void*)(mapStart+3),5,&out)&&out==UINT32_MAX-4);
 refuse((void*)(mapStart+3),6);refuse((void*)mapStart,0);refuse((void*)(mapStart-1),1);refuse(NULL,1);
 T(!xbox_VertexDmaOpen(&vertex_dma,(void*)mapStart,9,UINT32_MAX,model));refuse((void*)mapStart,1);
 mapStart=0x80009000u;mapBus=0x03ffafddu;T(!xbox_VertexDmaOpen(&vertex_dma,(void*)mapStart,37,0x03ffb000u,model));refuse((void*)mapStart,1);
 T(!xbox_VertexDmaSpan(NULL,data,1,&out));T(!xbox_VertexDmaSpan(&vertex_dma,data,1,NULL));
 T(eligible&&rejected&&partial&&aliases&&overflow==6);printf("layout=%u cases=%u eligible=%u fallback=%u partial=%u alias=%u old/new kernel-lookups=%u wrap/edge=%u\n",LAYOUT,cases,eligible,rejected,partial,aliases,lookups,overflow);return 0;
}
'''.replace('@EMITTER@',actual)
with tempfile.TemporaryDirectory() as t:
 p=Path(t);(p/'host.c').write_text(source)
 for n in (32,40,64):
  subprocess.run([os.environ.get('CC','cc'),'-std=c11','-O2','-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(root/'src'),'-I'+str(base/'src'),f'-DLAYOUT={n}',str(p/'host.c'),'-o',str(p/'host')],check=True);subprocess.run([str(p/'host')],check=True)
