// Synthetic geometry only. Compare each ordered native-boundary call, exact
// TL vertex bytes, resolved texture generation, status and output counters.
#include "xbox/modern_submit.h"
#include <bgfx/c99/bgfx.h>
#include <string.h>
#include <stdint.h>
#if !defined(RS3D_HOST_ORACLE)
#include <windows.h>
#endif
enum { N=8196, STORED_VERTS=36000, D=40, E=256 };
static ModernVert vert[N];
static ModernDraw draw[D];
#if defined(RS3D_PREFLIGHT_FIXTURE)
static unsigned change_later,observed_change[2];
#endif
static D3DTLVERTEX expected[STORED_VERTS];
typedef struct {uint32_t kind,n,pos,tex,w,gen;XboxNvState state;} Event;
static Event trace[E];static unsigned used,point,readat,readv,phase,failed,where,killResolve,killDraw,ng,nd,parity;
static unsigned casecount,refcopy,fastcopy,refcalls,fastcalls,totalpackets,largest,emptyRuns,negative,tailPackets,resolutions;
volatile uint32_t rs3d_submit_receipt[16];
static XboxNvTexture pool[2];static unsigned texgen[2];
#define VERIFY(c) do{if(!(c)&&!failed){failed=1;where=__LINE__;}}while(0)
void *rs3d_submit_copy_ref(void*a,const void*b,size_t n){refcopy+=(unsigned)n;++refcalls;return memcpy(a,b,n);}
void *rs3d_submit_copy_direct(void*a,const void*b,size_t n){fastcopy+=(unsigned)n;++fastcalls;return memcpy(a,b,n);}
bool rs3d_submit_ref(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
bool rs3d_submit_direct(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
static bool state_eq(const XboxNvState*a,const XboxNvState*b){
    return a->color==b->color&&a->alpha==b->alpha&&a->depth==b->depth&&a->blend==b->blend&&a->cull==b->cull&&
      a->rgba_write_mask==b->rgba_write_mask&&a->depth_write==b->depth_write&&a->linear_filter==b->linear_filter&&
      a->clamp_u==b->clamp_u&&a->clamp_v==b->clamp_v&&a->alpha_test==b->alpha_test&&a->fog==b->fog&&
      a->fog_argb==b->fog_argb&&!memcmp(a->scissor,b->scissor,sizeof a->scissor);
}
static void record(Event e,const D3DTLVERTEX*v){
#if defined(RS3D_PREFLIGHT_FIXTURE)
 if(change_later==2&&e.kind!=1&&e.state.scissor[0]==61&&e.state.scissor[2]==400)++observed_change[phase];
#endif
 if(!phase){
   if(used>=E||point+e.n>STORED_VERTS){VERIFY(false);return;}e.pos=point;trace[used++]=e;
   if(e.n){memcpy(expected+point,v,(size_t)e.n*sizeof *v);point+=e.n;}
 }else{
   if(readat>=used){VERIFY(false);return;}const Event*r=trace+readat++;
   VERIFY(r->kind==e.kind&&r->n==e.n&&r->tex==e.tex&&r->w==e.w&&r->gen==e.gen&&r->pos==readv);
   if(e.n){VERIFY(state_eq(&r->state,&e.state));VERIFY(!memcmp(expected+readv,v,(size_t)e.n*sizeof *v));readv+=e.n;}
 }
}
static const XboxNvTexture *resolve(uint16_t id,void*ctx){
#if defined(RS3D_PREFLIGHT_FIXTURE)
 if(change_later&&!ng){if(change_later==1)draw[2].dropAlpha0=19;else {draw[2].scissor[0]=61;draw[2].scissor[2]=400;}}
#endif
 VERIFY(ctx==pool);unsigned i=id&1u;pool[i]=(XboxNvTexture){.memory=pool+i,.width=16u+id,.height=32,.pitch=128,.swizzled=false};
 texgen[i]=++ng;Event e={.kind=1,.tex=id,.w=pool[i].width,.gen=ng};record(e,NULL);return ng==killResolve?NULL:pool+i;
}
bool xbox_NvDrawTL(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
 VERIFY(n&&n%3==0&&n<=4095);Event e={.kind=2,.n=n,.state=*s};
 if(t){VERIFY(t==pool||t==pool+1);unsigned index=(t==pool+1);e.tex=index+1;e.w=t->width;e.gen=texgen[index];}
 record(e,v);++nd;return nd!=killDraw;
}
static uint32_t rng=13427;
static uint32_t next(void){rng=rng*1664525u+1013904223u;return rng;}
static void setup(unsigned dc,unsigned n,unsigned variant){
 unsigned at=0;for(unsigned i=0;i<dc;i++){
  ModernDraw d={0};d.texture=(uint16_t)(i%5);d.colorSource=(i%3)?XBOX_NV_TEXTURE:XBOX_NV_VERTEX;
  d.alphaSource=(i%5==2)?XBOX_NV_MODULATE:XBOX_NV_VERTEX;
  d.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|((i&1)?BGFX_STATE_WRITE_Z|BGFX_STATE_DEPTH_TEST_LEQUAL:0);
  d.sampler=BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|((i&2)?BGFX_SAMPLER_POINT:0);
  d.scissor[0]=(uint16_t)(i%4);d.scissor[1]=0;d.scissor[2]=630;d.scissor[3]=480;d.fog=i&1;d.fogZ[1]=64;
  d.pixel[0]=d.pixel[1]=320;d.pixel[2]=d.pixel[3]=240;d.depth[0]=0;d.depth[1]=0;
  d.first=at;d.count=(i+1==dc)?n-at:3u*((n/3u)/dc);d.clipSpace=variant!=0;draw[i]=d;at+=d.count;
 }
 for(unsigned j=0;j<n;j+=3){
   unsigned type=variant==1?(j/3%19):variant==2?(j/3>=1358&&j/3<=1378?(j/3%4):0):variant==3?(next()%20):0;
   // All-out, clipped quad and uncut triangles coexist near packet-end.
   float x0=type==1?-2.0f:-0.75f,x1=0.65f,x2=0.2f;
   if(type==2)x0=x1=x2=4;
   for(unsigned z=0;z<3;z++){
    uint32_t rnd=next();ModernVert v={0};v.row=-1;
    v.tl=(D3DTLVERTEX){z==0?x0:z==1?x1:x2,z==2?0.7f:-0.5f,0.25f,1.0f,rnd,rnd^0x55aa55aa,(float)(rnd&7u)/9.0f,(float)(rnd%11)/13.0f};
    if(!variant){v.tl.sx=250.0f+v.tl.sx;v.tl.sy=160.0f+v.tl.sy;}
    vert[j+z]=v;
   }
 }
}
static void compare_case(unsigned dc,unsigned n,bool want){
#if defined(RS3D_PREFLIGHT_FIXTURE)
 ModernDraw original2=draw[2];
#endif
 XboxModernSubmitStats a,b;memset(&a,0x5a,sizeof a);memset(&b,0x5a,sizeof b);
 phase=0;point=used=ng=nd=0;bool x=rs3d_submit_ref(vert,n,draw,dc,resolve,pool,&a);
 unsigned nr=ng,dr=nd;if(!dr)++emptyRuns;if(!want)++negative;
 for(unsigned i=0;i<used;i++)if(trace[i].n){if(trace[i].n>largest)largest=trace[i].n;if(trace[i].n>=4074)++tailPackets;}
#if defined(RS3D_PREFLIGHT_FIXTURE)
 draw[2]=original2;
#endif
 phase=1;readat=readv=ng=nd=0;bool y=rs3d_submit_direct(vert,n,draw,dc,resolve,pool,&b);
 VERIFY(x==want&&x==y&&readat==used&&readv==point&&ng==nr&&nd==dr&&!memcmp(&a,&b,sizeof a));
 if(!want){XboxModernSubmitStats z;memset(&z,0x5a,sizeof z);VERIFY(!memcmp(&a,&z,sizeof a));}
#if defined(RS3D_PREFLIGHT_FIXTURE)
 draw[2]=original2;
#endif
 totalpackets+=dr;resolutions+=nr;parity+=point;++casecount;
}
static int suite(void){
 VERIFY(sizeof(D3DTLVERTEX)==32);compare_case(0,0,true);
 setup(1,N,0);compare_case(1,N,true);
 setup(1,N,2);compare_case(1,N,true);
 setup(2,N,1);compare_case(2,N,true);
 for(unsigned i=0;i<48;i++){unsigned dc=1+next()%D,n=3u*(dc+next()%2450u);setup(dc,n,3);compare_case(dc,n,true);}
 setup(5,8130,1);draw[4].first++;compare_case(5,8130,false);draw[4].first--;draw[3].shiny=1;compare_case(5,8130,false);
 setup(1,N,0);vert[0].row=0;compare_case(1,N,false);vert[0].row=-1;vert[6300].row=0;compare_case(1,N,false);
 setup(1,N,3);killDraw=2;compare_case(1,N,false);killDraw=0;
 setup(12,7740,3);killResolve=3;compare_case(12,7740,false);killResolve=0;
 setup(2,399,1);for(unsigned j=0;j<399;j++)vert[j].tl.sx=4;compare_case(2,399,true);
#if defined(RS3D_PREFLIGHT_FIXTURE)
 // Both paths use the already-validated direct staging. Isolate the new first pass.
 setup(6,96,0);change_later=1;compare_case(6,96,false);change_later=2;compare_case(6,96,true);change_later=0;
 VERIFY(observed_change[0]>0&&observed_change[0]==observed_change[1]);
 VERIFY(largest==4095&&tailPackets>3&&refcopy==fastcopy&&fastcopy>0&&refcalls==fastcalls&&fastcalls>0);
#else
 VERIFY(largest==4095&&tailPackets>3&&refcopy>fastcopy&&fastcopy>0&&refcalls>fastcalls&&fastcalls>0);
#endif
 rs3d_submit_receipt[1]=failed?2:1;rs3d_submit_receipt[2]=where;rs3d_submit_receipt[3]=casecount;rs3d_submit_receipt[4]=totalpackets;
 rs3d_submit_receipt[5]=parity;rs3d_submit_receipt[6]=refcopy;rs3d_submit_receipt[7]=fastcopy;rs3d_submit_receipt[8]=refcalls;rs3d_submit_receipt[9]=fastcalls;
 rs3d_submit_receipt[10]=negative;rs3d_submit_receipt[11]=resolutions;rs3d_submit_receipt[12]=tailPackets;rs3d_submit_receipt[13]=emptyRuns;rs3d_submit_receipt[14]=largest;
 __asm__ volatile("" ::: "memory");rs3d_submit_receipt[0]=0x52535344;return failed?1:0;
}
#if defined(RS3D_HOST_ORACLE)
int rs3d_submit_host(void){return suite();}
#else
int main(void){(void)suite();for(;;)Sleep(1000);return 0;}
#endif
