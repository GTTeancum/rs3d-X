// Donor-free Xbox differential. One *unmodified* ordinary material implementation
// is linked under ref_ names; the candidate uses the same live HAL/driver and
// original CI4/CI8 conversion routines. Only one physical Xemu/Xbox is used.
#include <windows.h>
#include <hal/video.h>
#include <hal/debug.h>
#include <xboxkrnl/xboxkrnl.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "re/hook.h"
#include "bgfx_glue/modern.h"
#include "xbox/bgfx_texture.h"
#include "xbox/hd720_device.h"
#include "xbox/hd720_sdk.h"
#define REF(n) extern __typeof__(modern_Tex##n) ref_modern_Tex##n
REF(Init);REF(FreeAll);REF(Create);REF(GetSize);REF(GetFlags);REF(GetPalette);REF(RotatePalette);REF(Lock);REF(Unlock);REF(ConvertFrame);REF(GetPixelFormat);REF(Info);REF(Color);REF(Bind);REF(DestroyPending);
#define T(i,n) ((i)?modern_Tex##n:ref_modern_Tex##n)
unsigned char re_image[0x400000] __asm__("re_image");
D3DTexRecord *g_d3dTextures[2048];D3DState g_menuScaleD3D;ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};
enum{MAGIC,VER,PAGES,ENC,REF_ALLOC,IDX_ALLOC,ELIGIBLE,FALLBACK,ROT,UNLOCKED,OUTOFRANGE,ORDER,PIXREF,PIXCMP,SCANREF,SCANCMP,SHOW,RETIRE,CREATED,FREED,UPLOADED,PEAK_SAVED,FILTMIP,CLOSED,TERM,WORDS};
volatile uint32_t xbox_index8_receipt[WORDS],xbox_index8_failure[10];
#define R xbox_index8_receipt
static unsigned phase,arm,seq;
static void stop(unsigned kind,unsigned a,unsigned b,unsigned want,unsigned got){
 xbox_index8_failure[0]=kind;xbox_index8_failure[1]=phase;xbox_index8_failure[2]=arm;xbox_index8_failure[3]=seq;
 xbox_index8_failure[4]=a;xbox_index8_failure[5]=b;xbox_index8_failure[6]=want;xbox_index8_failure[7]=got;
 xbox_index8_failure[8]=VIDEOREG(0x00600800u)&0x03ffffffu;xbox_index8_failure[9]=R[TERM];
 R[TERM]=0x4641494c;for(;;)Sleep(1000);
}
#define Q(v,k) do{if(!(v))stop(k,__LINE__,0,1,0);}while(0)
static void* __stdcall TestMalloc(u32 n,u32 tag){(void)tag;return malloc(n);}
static void __stdcall TestFree(void *p){free(p);}
static void __cdecl TestAssert(const char *e,const char *f,int l){(void)e;(void)f;stop(1,l,0,0,1);}
void __fastcall hal_BlitSetInvertAlpha(u8 invert){g_halBlitInvertAlpha=invert;}
RE_HOOK(0x005846F0,TestMalloc);RE_HOOK(0x00584960,TestFree);RE_HOOK(0x0059DCF0,TestAssert);RE_HOOK(0x0057C8D0,hal_BlitSetInvertAlpha);
void re_Log(const char *fmt,...){char b[160];va_list ap;va_start(ap,fmt);vsnprintf(b,sizeof b,fmt,ap);va_end(ap);debugPrint("%s\n",b);}
enum{W=1280,H=720,NM=7,BG=0xff17142d};
static const unsigned ws[NM]={64,64,16,32,64,32,32},hs[NM]={64,32,16,64,32,64,64};
static const unsigned fl[NM]={HALTEX_CI4|0x300,HALTEX_CI8|HALTEXF_SINGLELEVEL,HALTEX_CI4,HALTEX_CI8|HALTEXF_ALPHA,HALTEX_CI8|HALTEXF_COLOURKEY,HALTEX_CI8|0x20,HALTEX_CI8|HALTEXF_ALPHAPLANE8};
static u16 ids[2][NM],handles[2][NM];static uint32_t golden[W*H],samples[3];
static uint8_t bytes[4096],palette[1024],plane[4096],locked[8192];static uint32_t key;
static void src(unsigned j,unsigned k){
 unsigned ent=(fl[j]&HALTEXF_KIND_MASK)==HALTEX_CI4?16:256;
 unsigned stride=(fl[j]&HALTEXF_ALPHA)?4:3,w=ws[j],h=hs[j];
 for(unsigned e=0;e<ent;e++){palette[e*stride]=e*79u+j*17u+k*37u+31;palette[e*stride+1]=e*27u+j*39u+k*71u+13;palette[e*stride+2]=e*61u+j*23u+k*29u+7;if(stride==4)palette[e*4+3]=e*3u-1u;}
 key=palette[9*stride]|(palette[9*stride+1]<<8)|(palette[9*stride+2]<<16);
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){unsigned n=w*y+x,v=(x/3+y*13+(x*y)/9+k*17u)&(ent-1);
  if((x==0&&y==0)||(x>=w-12&&y<10))v=2;
  if(ent==16){if(!(x&1))bytes[n/2]=v<<4;else bytes[n/2]|=v;}else bytes[n]=v;plane[n]=255;
 }
}
static uint32_t rgb(unsigned lane,unsigned j,float u,float v){
 f32 c[3];Q(T(lane,Color)(ids[lane][j],u,v,c),4);uint32_t z=0xff000000;
 for(unsigned q=0;q<3;q++)z|=(uint32_t)(255*c[q]+0.5f)<<(16-q*8);return z;
}
static const XboxNvTexture *bind(unsigned lane,unsigned j){
 u16 h=T(lane,Bind)(ids[lane][j]);Q(h!=UINT16_MAX,5);const XboxNvTexture *t=xbox_BgfxTexture(h);
 Q(t&&t->memory&&t->swizzled&&t->width==ws[j]&&t->height==hs[j]&&t->indexed8==(lane&&j<2),6);handles[lane][j]=h;return t;
}
static void make(unsigned lane){T(lane,Init)();for(unsigned j=0;j<NM;j++){
 src(j,0);u8 *levels[]={bytes,plane};ids[lane][j]=T(lane,Create)(UINT16_MAX,levels,palette,ws[j],hs[j],fl[j],1,0,&key);Q(ids[lane][j]!=UINT16_MAX,7);
 u16 w,h,flags;ModernTexScale s;T(lane,GetSize)(ids[lane][j],&w,&h);Q(w==ws[j]&&h==hs[j]&&T(lane,GetFlags)(ids[lane][j])==fl[j]&&T(lane,Info)(ids[lane][j],&flags,&s)&&flags==fl[j],8);
 const XboxNvTexture*t=bind(lane,j);unsigned n=MmQueryAllocationSize(t->memory);
 if(j<2){unsigned exact=lane?(j?4096:8192):(j?8192:16384);if(n!=exact)stop(9,lane,j,exact,n);R[lane?IDX_ALLOC:REF_ALLOC]+=n;if(lane)++R[ELIGIBLE];}
 else if(lane){Q(!xbox_BgfxIsIndex8(handles[lane][j]),9);++R[FALLBACK];}
}}
static void edit(unsigned lane){for(unsigned j=0;j<2;j++){
 if(phase==1){Q(T(lane,RotatePalette)(ids[lane][j],1,6,j?1:-1),11);++R[ROT];}
 if(phase==2){unsigned n=ws[j]*hs[j],ent=j?256:16;HalTexLock k={0};T(lane,Lock)(ids[lane][j],&k);Q(k.bufferSize==n+3*ent,12);
  src(j,1);u8 *levels[]={bytes,plane};T(lane,ConvertFrame)(&k,locked,ids[lane][j],levels,palette,NULL);if(!j)locked[0]=251;
  T(lane,Unlock)(&k,locked);++R[UNLOCKED];
  if(!j){uint32_t z=0xff000000u|((unsigned)palette[0]<<16)|(palette[1]<<8)|palette[2];if(rgb(lane,0,0,0)!=z)stop(13,0,0,z,rgb(lane,0,0,0));++R[OUTOFRANGE];}
 }
}}
static void quad(unsigned lane,unsigned j,unsigned x,unsigned y,unsigned w,unsigned h,uint32_t mode,float u0,float v0,float u1,float v1){
 XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_TEXTURE,.rgba_write_mask=15,.linear_filter=!!(mode&1),.clamp_u=!!(mode&2),.clamp_v=!!(mode&4),.scissor={0,0,W,H}};
 const unsigned a[6]={0,1,0,1,1,0},b[6]={0,0,1,0,1,1};D3DTLVERTEX vs[6];
 for(unsigned i=0;i<6;i++)vs[i]=(D3DTLVERTEX){(float)(x+a[i]*w),(float)(y+b[i]*h),.5f,(mode&8&&a[i])?.5f:1.f,0xffffffff,0, a[i]?u1:u0,b[i]?v1:v0};
 Q(xbox_NvDrawTL(vs,6,&s,bind(lane,j)),15);
}
static void render(unsigned lane){edit(lane);unsigned logical=seq&1;Q(xbox_NvBeginPicture(logical,true,BG),16);
 quad(lane,0,6,8,614,278,1|2|4,0,0,1,1);quad(lane,1,630,8,644,278,1|8,-.7f,1.25f,2.1f,-.25f);
 quad(lane,2,24,306,230,230,0,0,0,1,1);quad(lane,3,272,306,230,230,3,.9f,-.15f,-1.f,1.25f);
 quad(lane,4,517,306,230,230,5,0,0,1,1);quad(lane,5,761,306,230,230,0,0,0,1,1);quad(lane,6,1005,306,250,230,7,0,0,1,1);
 float u=.5f/64.f,v=.5f/64.f,a=60.5f/64.f,b=3.5f/64.f;
 samples[0]=rgb(lane,0,u,v);quad(lane,0,64,584,168,95,6,u,v,u,v);
 samples[1]=rgb(lane,0,a,b);quad(lane,0,300,584,168,95,6,a,b,a,b);
 if(phase==3){
  // A queued old-palette draw followed by a true material palette update;
  // no frame fence, readback or queue reset is inserted between the two.
  Q(T(lane,RotatePalette)(ids[lane][0],1,6,-1),17);++R[ROT];
 }
 samples[2]=rgb(lane,0,a,b);quad(lane,0,540,584,168,95,6,a,b,a,b);
 if(phase==3){Q(samples[1]!=samples[2],18);++R[ORDER];}
 uint32_t pitch;const volatile uint32_t *p=xbox_NvReadBack(&pitch);Q(p&&pitch==W*4,20);
 for(unsigned j=0;j<3;j++){unsigned x=(unsigned[]){100,340,580}[j],y=620;if(p[y*W+x]!=samples[j])stop(21,x,y,samples[j],p[y*W+x]);}
 unsigned active=0;for(unsigned i=0;i<W*H;i++){uint32_t v=p[i];active+=v!=BG;if(lane){if(v!=golden[i])stop(22,i%W,i/W,golden[i],v);}else golden[i]=v;}
 Q(active>450000,23);R[lane?PIXCMP:PIXREF]+=W*H;Q(xbox_NvEndExtra()&&xbox_NvHdShow(logical)&&xbox_NvHdQuiesce(),24);
 p=xbox_NvReadPresented(&pitch);pb_present_ring_receipt rr;Q(p&&pitch==W*4&&pb_get_present_ring_receipt(&rr)&&rr.running&&!rr.debug&&(uint32_t)MmGetPhysicalAddress((void*)p)==rr.scanout_bus,25);
 for(unsigned i=0;i<W*H;i++)if(p[i]!=golden[i])stop(26,i%W,i/W,golden[i],p[i]);R[lane?SCANCMP:SCANREF]+=W*H;
 XboxHdPresentStats st=xbox_NvHdStats();++seq;Q(st.issued==seq&&st.retired==seq&&st.max_pending==1,27);R[SHOW]=st.issued;R[RETIRE]=st.retired;
}
int main(void){
 R[MAGIC]=0x50384958;R[VER]=1;R[TERM]=0x4c495645;R[ENC]=XVideoGetEncoderSettings();Q(R[ENC]&VIDEO_MODE_720P,30);MM_STATISTICS m={.Length=sizeof m};
 Q(MmQueryStatistics(&m)==0&&(R[PAGES]=m.TotalPhysicalPages)==16384&&xbox_NvInitPictures(),31);
 for(arm=0;arm<2;arm++)make(arm);
 for(phase=0;phase<4;phase++)for(arm=0;arm<2;arm++)render(arm);
 for(arm=0;arm<2;arm++){
  g_modernOptions.filter=MODERN_FILTER_MIPMAPS;Q(T(arm,Bind)(ids[arm][0])==UINT16_MAX,32);
  g_modernOptions.filter=MODERN_FILTER_ORIGINAL;Q(bind(arm,0),33);++R[FILTMIP];
 }
 for(arm=0;arm<2;arm++){T(arm,FreeAll)();T(arm,DestroyPending)();for(unsigned j=0;j<NM;j++)Q(!xbox_BgfxTexture(handles[arm][j]),34);}
 XboxIndex8Stats t=xbox_NvIndex8Stats();R[CREATED]=t.created;R[FREED]=t.freed;R[UPLOADED]=t.uploads;R[PEAK_SAVED]=t.peak_saved_pages;
 Q(!t.live&&!t.original_pages&&!t.index_pages&&t.created==3&&t.freed==3&&t.uploads==8&&t.peak_saved_pages==3,35);
 Q(xbox_NvShutdown(),36);pb_present_ring_receipt rr;Q(pb_get_present_ring_receipt(&rr)&&!rr.running,37);R[CLOSED]=1;R[TERM]=0x50415353;
 for(;;)Sleep(1000);
}
