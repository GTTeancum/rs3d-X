// Source-only, donor-free: production CPU front lock and real native scanout.
// Logical picture 0 is independently drawn with the original 640x480 upload;
// picture 1 is written ONLY by the actual modern_UnlockFrameBuffer path.
#include <windows.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"
#include "xbox/hd720_device.h"
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_slots.h"
enum{MGC,VER,LAZY,ENC,STOCK,ALLOC,REQUEST,MODES,LOCKS,LOGICAL_SAMPLES,CURRENT,DISPLAY,BARS,DIRTY,NOOP,
     UPLOADS,SHELL_DRAWS,BEGINS,ENDS,ISSUED,RETIRED,COW,WHOLE,MAXP,DEBUG,CLOSED,CREATES,FREES,EMPTY_FREE,LIVE,PEAK,CHECKED_DRAW,IDLE,PAIRED,RAW,STAGE=RAW+16,WORDS};
volatile uint32_t xbox_hd_lazy_receipt[WORDS],xbox_hd_lazy_failure[8];
#define R xbox_hd_lazy_receipt
static unsigned depth,step,up_count,draw_count,start_count,end_count;
static uint8_t *ref_rgba;
static uint32_t *reference;
static XboxNvTexture full;
static void fail(unsigned n,unsigned x,unsigned y,unsigned got,unsigned want){
 volatile uint32_t *f=xbox_hd_lazy_failure;f[0]=n;f[1]=depth;f[2]=step;f[3]=x;f[4]=y;f[5]=got;f[6]=want;f[7]=VIDEOREG(0x00600800u)&0x03ffffffu;R[STAGE]=0x4641494c;for(;;)Sleep(1000);}
#define REQ(v,n) do{if(!(v))fail(n,0,0,0,1);}while(0)
// These symbols interpose ONLY modern_device.c's public calls and forward them.
// Renderer and reference use the unmodified driver with real synchronization.
/* The executable instruments only modern_device.c, never the unchanged
 * oracle texture/quad. Every statistic comes from an actual kernel query.
 * RAW[4*n + 0/1/2/3] = free just before/after real create, before/after real free. */
static XboxNvTexture *owner;
static void *pixels;
static unsigned lifecycle; /* 0 absent/ready,1 updated,2 begun,3 drawn,4 ended */
static unsigned pages(void){
 MM_STATISTICS m={.Length=sizeof m};REQ(NT_SUCCESS(MmQueryStatistics(&m))&&m.TotalPhysicalPages==16384,50);
 return m.AvailablePages;
}
static void idle(void){
 if(R[LAZY])REQ(!owner&&!pixels&&!R[LIVE]&&!lifecycle,51);
 else REQ(owner&&pixels&&owner->memory==pixels&&R[LIVE]==1&&(lifecycle==0||lifecycle==4),52);
 ++R[IDLE];
}
bool proof_shell_create(XboxNvTexture*t,uint32_t w,uint32_t h,const uint8_t*p,uint32_t pitch){
 unsigned i=R[CREATES];REQ(i<4&&!owner&&!pixels&&t&&!t->memory&&!p&&!pitch&&w==640&&h==480,2);
 unsigned n=pages();bool ok=xbox_NvTextureCreate(t,w,h,p,pitch);unsigned after=pages();
 if(ok){
  R[ALLOC]=MmQueryAllocationSize(t->memory);R[REQUEST]=t->pitch*t->height;
  REQ(t->memory&&!t->swizzled&&t->width==640&&t->height==480&&t->pitch==2560,3);
  REQ(R[ALLOC]==1228800&&R[REQUEST]==1228800,53);
  R[RAW+4*i]=n;R[RAW+4*i+1]=after;
  if(n<after||n-after!=300)fail(54,i,0,n-after,300);
  ++R[CREATES];R[LIVE]=R[PEAK]=1;owner=t;pixels=t->memory;lifecycle=0;
 }
 return ok;
}
void proof_shell_destroy(XboxNvTexture*t){
 if(!t||!t->memory){REQ(t&&!owner&&!pixels&&!R[LIVE]&&R[LAZY],55);++R[EMPTY_FREE];xbox_NvTextureDestroy(t);return;}
 REQ(t==owner&&t->memory==pixels&&R[LIVE]==1&&lifecycle==4&&R[FREES]<R[CREATES],56);
 unsigned i=R[FREES],pre=pages();xbox_NvTextureDestroy(t);unsigned post=pages();
 R[RAW+4*i+2]=pre;R[RAW+4*i+3]=post;
 REQ(!t->memory&&t->width==0&&t->height==0&&t->pitch==0,57);
 if(post<pre||post-pre!=300)fail(58,i,0,post-pre,300);
 ++R[PAIRED];++R[FREES];owner=NULL;pixels=NULL;R[LIVE]=0;lifecycle=0;
}
bool proof_shell_update(XboxNvTexture*t,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t*p,uint32_t pitch){
 ++up_count;REQ(owner&&t==owner&&t->memory==pixels&&R[LIVE]==1&&(!lifecycle||lifecycle==4),59);
 REQ(!x&&!y&&w==640&&h==480&&pitch==2560,4);
 bool ok=xbox_NvTextureUpdate(t,x,y,w,h,p,pitch);if(ok)lifecycle=1;return ok;
}
bool proof_shell_begin(unsigned p,bool c,uint32_t arg){++start_count;bool ok=xbox_NvBeginPicture(p,c,arg);if(ok&&lifecycle==1){REQ(!c&&!arg,60);lifecycle=2;}return ok;}
bool proof_shell_end(void){++end_count;bool ok=xbox_NvEndExtra();if(ok&&lifecycle==3)lifecycle=4;return ok;}
bool proof_shell_draw(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
 ++draw_count;if(t){
  REQ(t==owner&&t->memory==pixels&&R[LIVE]==1&&lifecycle==2&&n==6,61);
  REQ(s->color==XBOX_NV_TEXTURE&&s->alpha==XBOX_NV_TEXTURE&&s->alpha_test&&!s->linear_filter&&s->clamp_u&&s->clamp_v&&s->rgba_write_mask==15,62);
  REQ(s->scissor[0]==160&&!s->scissor[1]&&s->scissor[2]==960&&s->scissor[3]==720,63);
  const unsigned x[6]={0,1,0,1,1,0},y[6]={0,0,1,0,1,1};
  for(unsigned i=0;i<6;++i)REQ(v[i].sx==(x[i]?1120.f:160.f)&&v[i].sy==(y[i]?720.f:0.f)&&v[i].sz==0.f&&v[i].rhw==1.f&&v[i].color==0xffffffffu&&!v[i].specular&&v[i].tu==(float)x[i]&&v[i].tv==(float)y[i],64);
 }
 bool ok=xbox_NvDrawTL(v,n,s,t);if(ok&&t){++R[CHECKED_DRAW];lifecycle=3;}return ok;
}
static uint16_t pack(uint32_t p){return (uint16_t)(((p>>8)&0xf800)|((p>>5)&0x07e0)|((p>>3)&31));}
static uint32_t unpack(uint16_t w){unsigned r=(w>>11)&31,g=(w>>5)&63,b=w&31;return ((r<<3|r>>2)<<16)|((g<<2|g>>4)<<8)|(b<<3|b>>2);}
static uint32_t field(unsigned x,unsigned y){return ((x==7||x==1272)&&y>7&&y<701)?0xff824b76:((x>=67&&x<1213&&y>=117&&y<563)?0xff59a86c:0xff16374f);}
static unsigned pattern(unsigned x,unsigned y){unsigned k=(x*3u+y*5u)&7u;return ((k&1?0xe3u:0x19u)<<16)|((k&2?0xcbu:0x2bu)<<8)|(k&4?0xd7u:0x31u);}
static bool sparse(unsigned x,unsigned y){unsigned b=y/16u;return (b==0||b==10||b==17||b==29)&&((x<2||x>=638)||(298<=x&&x<303&&(y%16<=1||y%16>=14)));}
static void rect(unsigned a,unsigned t,unsigned b,unsigned e,unsigned c){
 XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,1280,720}};
 const uint32_t x[]={a,b,a,b,b,a},y[]={t,t,e,t,e,e};D3DTLVERTEX v[6];for(unsigned i=0;i<6;++i)v[i]=(D3DTLVERTEX){x[i],y[i],.5f,1,c,0,0,0};
 REQ(xbox_NvDrawTL(v,6,&s,NULL),10);}
static void backdrop(unsigned pic){REQ(xbox_NvBeginPicture(pic,true,0xff16374f),11);rect(67,117,1213,563,0xff59a86c);rect(7,8,8,701,0xff824b76);rect(1272,8,1273,701,0xff824b76);REQ(xbox_NvEndExtra(),12);}
static void full_reference(void){
 XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_TEXTURE,.alpha_test=true,.rgba_write_mask=15,.clamp_u=true,.clamp_v=true,.linear_filter=false,.scissor={160,0,960,720}};
 const D3DTLVERTEX q[]={{160,0,0,1,0xffffffff,0,0,0},{1120,0,0,1,0xffffffff,0,1,0},{160,720,0,1,0xffffffff,0,0,1},
 {1120,0,0,1,0xffffffff,0,1,0},{1120,720,0,1,0xffffffff,0,1,1},{160,720,0,1,0xffffffff,0,0,1}};
 REQ(xbox_NvTextureUpdate(&full,0,0,640,480,ref_rgba,2560)&&xbox_NvBeginPicture(0,false,0)&&xbox_NvDrawTL(q,6,&s,&full)&&xbox_NvEndExtra(),13);}
static void verify(unsigned phase){
 idle();
 uint32_t pitch=0;const uint32_t *p=xbox_NvReadPicture(0,&pitch);REQ(p&&pitch==5120,14);memcpy(reference,p,921600u*4);
 for(unsigned path=0;path<2;++path){p=path?xbox_NvReadPresented(&pitch):xbox_NvReadPicture(1,&pitch);REQ(p&&pitch==5120,15);
  if(path){pb_present_ring_receipt r;REQ(pb_get_present_ring_receipt(&r)&&r.running&&!r.debug&&r.scanout_bus==(uint32_t)MmGetPhysicalAddress((void*)p),16);}
  for(unsigned y=0;y<720;++y)for(unsigned x=0;x<1280;++x){unsigned i=y*1280+x,want=reference[i],actual=((const volatile uint32_t*)p)[i];
    if(want!=actual)fail(17+path,x,y,actual,want);
    if(x<160||x>=1120){const uint32_t edge=phase==5?0xff000000u:field(x,y);if(want!=edge)fail(19,x,y,want,edge);}
    else if(phase==0){uint32_t c=field(x,y);if(want!=c)fail(20,x,y,want,c);}
    else if(((x-160)%3)!=1 && y%3!=1){ // interior nearest is unambiguous, independent of the real reference draw
      unsigned lx=(2*(x-160)+1)/3,ly=(2*y+1)/3,c=pattern(lx,ly);if(depth==16){uint16_t v=pack(c);if(phase>=2&&sparse(lx,ly))v^=0xffff;c=unpack(v);}else if(phase>=2&&sparse(lx,ly))c^=0xffffff;
      if(want!=(c|0xff000000u))fail(21,x,y,want,c|0xff000000u);}
  }R[path?DISPLAY:CURRENT]+=921600;R[BARS]+=320*720;
 }}
static void edit(unsigned phase){HalFrameBufferInfo fb;REQ(modern_LockFrameBuffer(0,&fb),22);++R[LOCKS];idle();REQ(fb.width==640&&fb.height==480&&fb.bpp==depth&&fb.pitch==640*depth/8,23);
 unsigned dirty=0;for(unsigned y=0;y<480;++y)for(unsigned x=0;x<640;++x){unsigned i=y*640+x;
  unsigned old=phase==1?(field(160+(6*x+3)/4,(6*y+3)/4)&0xffffff):pattern(x,y);if(depth==16)old=pack(old);
  unsigned got=depth==16?((uint16_t*)fb.pixels)[i]:((uint32_t*)fb.pixels)[i]&0xffffff;
  if(got!=old)fail(24,x,y,got,old);
  unsigned base=pattern(x,y);if(depth==16)base=pack(base);unsigned v=phase==1?base:sparse(x,y)?(base^(depth==16?0xffffu:0xffffffu)):base;
  if(depth==16)((uint16_t*)fb.pixels)[i]=(uint16_t)v;else ((uint32_t*)fb.pixels)[i]=v|(((x+y)&1)?0xe0000000u:0);
  uint32_t c=depth==16?unpack((uint16_t)v):v;uint8_t *d=ref_rgba+4*i;d[0]=c>>16;d[1]=c>>8;d[2]=c;d[3]=v!=old?255:0;dirty+=(v!=old);
 }R[LOGICAL_SAMPLES]+=640*480;R[DIRTY]+=dirty;
 unsigned u=up_count,g=draw_count,b=start_count,e=end_count;REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),25);
 unsigned n=1;REQ(up_count-u==n&&draw_count-g==n&&start_count-b==1&&end_count-e==1,26);
 R[UPLOADS]+=n;R[SHELL_DRAWS]+=n;++R[BEGINS];++R[ENDS];full_reference();verify(phase);}
int main(void){
 R[MGC]=0x4c465332;R[VER]=1;R[STAGE]=0x4c495645;
#if defined(RS3D_NV2A_HD_LAZY_FULL_SHELL) && RS3D_NV2A_HD_LAZY_FULL_SHELL
 R[LAZY]=1;
#endif
 R[ENC]=XVideoGetEncoderSettings();REQ(R[ENC]&VIDEO_MODE_720P,1);MM_STATISTICS m={.Length=sizeof m};REQ(MmQueryStatistics(&m)==0,27);R[STOCK]=m.TotalPhysicalPages;REQ(R[STOCK]==16384,28);
 ref_rgba=malloc(640*480*4);reference=malloc(1280*720*4);REQ(ref_rgba&&reference,29);xbox_HdSetDomain(false);
 REQ(modern_Init(640,480,32,0,0,1,0),30);idle();REQ(xbox_NvTextureCreate(&full,640,480,NULL,0),31);
 XboxHdLayout layout;REQ(pb_hd_layout(&layout)&&layout.w==1280&&layout.h==720&&layout.color_pitch==5120&&layout.color_count==3&&!layout.extra_buffers&&layout.debug_allocation>=3686400u,45);
 for(unsigned slot=0;slot<3;++slot){const void *s=pb_hd_slot_cpu(slot);REQ(s&&layout.debug_bus!=(uint32_t)MmGetPhysicalAddress((void*)s),46);}
 for(unsigned pass=0;pass<2;++pass){depth=pass?16:32;step=0;REQ(modern_SetMode(640,480,depth,0,0,1),32);xbox_HdSetDomain(true);REQ(modern_SetMode(640,480,depth,0,0,1)&&xbox_HdIsMission(),33);++R[MODES];
  backdrop(0);backdrop(1);modern_Flip();REQ(xbox_NvHdQuiesce(),34);verify(0);
  step=1;edit(1);step=2;edit(2);step=3;HalFrameBufferInfo fb;REQ(modern_LockFrameBuffer(0,&fb),35);++R[LOCKS];idle();
  if(depth==32)((uint32_t*)fb.pixels)[960]^=0x7f000000;
  unsigned u=up_count,g=draw_count,b=start_count,e=end_count;REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),36);
  REQ(u==up_count&&g==draw_count&&b==start_count&&e==end_count,37);++R[NOOP];verify(3);
  step=4;REQ(modern_LockFrameBuffer(1,&fb),38);++R[LOCKS];idle();if(depth==16)((uint16_t*)fb.pixels)[9]^=0xffff;else((uint32_t*)fb.pixels)[9]^=0xffffff;
  REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),39);REQ(u==up_count&&g==draw_count&&b==start_count&&e==end_count,40);verify(4);
  step=5;xbox_HdSetDomain(false);REQ(modern_SetMode(640,480,depth,0,0,1)&&!xbox_HdIsMission(),41);verify(5);
 }
 XboxHdPresentStats h=xbox_NvHdStats();R[ISSUED]=h.issued;R[RETIRED]=h.retired;R[COW]=h.native_copy;R[WHOLE]=h.whole_remap;R[MAXP]=h.max_pending;REQ(h.issued==h.retired&&h.issued>=8&&h.max_pending==1,42);
 xbox_NvTextureDestroy(&full);modern_Shutdown();pb_present_ring_receipt snap;REQ(pb_get_present_ring_receipt(&snap)&&!snap.running,43);
 R[DEBUG]=VIDEOREG(0x00600800u)&0x03ffffffu;REQ(R[DEBUG]==layout.debug_bus,44);R[DEBUG]=1;
 REQ(R[CREATES]==(R[LAZY]?4u:1u)&&R[FREES]==R[CREATES]&&R[EMPTY_FREE]==R[LAZY]&&R[PAIRED]==R[CREATES],65);
 REQ(!R[LIVE]&&!owner&&!pixels&&R[PEAK]==1&&R[CHECKED_DRAW]==4&&R[IDLE]==21,66);
 for(unsigned j=4*R[CREATES];j<16;++j)REQ(!R[RAW+j],67);
 free(ref_rgba);free(reference);R[CLOSED]=1;R[STAGE]=0x50415353;for(;;)Sleep(1000);
}
