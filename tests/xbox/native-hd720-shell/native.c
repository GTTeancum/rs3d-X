// Actual proposed HD modern_device lock/mode/show/repaint and complete normal
// NV2A driver, not the special fixture draw shim. Only the inactive title/game
// side is stubbed. Pattern uses no game assets. Both shell formats are tested.
#include <windows.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"
#include "xbox/hd720_device.h"
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_slots.h"
#include "xbox/hd720_shell.h"
enum{MGC,VER,ENC,INIT,MODES,FLIGHTS,LOCKS,TOP_PIX,EDIT_PIX,REPAINT_PIX,MARGINS_PIX,BACK_PIX,LOGICAL_PIX,EDITED,NOOP_WRITES,SHOW,RETIRE,COPY,FULL,MAXP,CLOSED,PHASE,WORDS};
volatile uint32_t xbox_hd_shell_receipt[WORDS],xbox_hd_shell_failure[8];
#define R xbox_hd_shell_receipt
extern volatile uint32_t xbox_hd_shell_reset_count,xbox_hd_shell_reset_domain;
static unsigned bpp;
static void fail(unsigned n,unsigned x,unsigned y,unsigned got,unsigned want){xbox_hd_shell_failure[0]=n;xbox_hd_shell_failure[1]=bpp;xbox_hd_shell_failure[2]=x;xbox_hd_shell_failure[3]=y;xbox_hd_shell_failure[4]=got;xbox_hd_shell_failure[5]=want;xbox_hd_shell_failure[6]=VIDEOREG(0x00600800u)&0x03ffffffu;xbox_hd_shell_failure[7]=R[PHASE];R[PHASE]=0x4641494c;for(;;)Sleep(1000);}
#define REQ(v,n) do{if(!(v))fail(n,0,0,0,1);}while(0)
static unsigned rgb32(unsigned k){static const unsigned c[]={0xff193958,0xff5fb589,0xffde9250,0xff3a4fd1,0xffb206cc,0xfffefec4,0xff02aabb,0xffdec070};return c[k];}
static uint16_t pack(unsigned c){return ((c>>8)&0xf800)|((c>>5)&0x07e0)|((c>>3)&31);}
static uint32_t expand(uint16_t v){unsigned r=(v>>11)&31,g=(v>>5)&63,b=v&31;return 0xff000000u|(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|((b<<3)|(b>>2));}
static bool in(unsigned x,unsigned y,unsigned a,unsigned t,unsigned r,unsigned b){return x>=a&&x<r&&y>=t&&y<b;}
static unsigned base_pixel(unsigned x,unsigned y){
 if(y>=503&&y<549&&x>=825&&x<857&&!(x&1))return rgb32(2);
 if(y>=22&&y<698&&(x==3||x==1276))return rgb32(3);
 if(in(x,y,70,129,1194,542))return rgb32(1);
 return rgb32(0);
}
static unsigned edit_k(unsigned x,unsigned y){if(in(x,y,0,0,2,2))return 5;if(in(x,y,446,338,450,340))return 6;if(in(x,y,638,478,640,480))return 7;return 0;}
static unsigned expected(unsigned x,unsigned y,unsigned stage){
 if(stage==3&&(x<160||x>=1120))return 0xff000000;
 if(stage&&x>=160&&x<1120){unsigned k=edit_k((2*(x-160)+1)/3,(2*y+1)/3);if(k)return bpp==16?expand(pack(rgb32(k))):rgb32(k);}
 return base_pixel(x,y);
}
static void pixels(unsigned stage,unsigned ctr,bool black,unsigned logical){
 uint32_t pitch;const uint32_t *p;
 if(logical<2)p=xbox_NvReadPicture(logical,&pitch);
 else{p=xbox_NvReadPresented(&pitch);REQ(p,38);pb_present_ring_receipt r;REQ(pb_get_present_ring_receipt(&r)&&r.running&&!r.debug,39);REQ((uint32_t)MmGetPhysicalAddress((void*)p)==r.scanout_bus,40);}
 REQ(p&&pitch==XHD_PITCH,41);
 for(unsigned y=0;y<720;++y)for(unsigned x=0;x<1280;++x){uint32_t want=black?0xff000000:expected(x,y,stage),got=((const volatile uint32_t*)p)[1280*y+x];if(got!=want)fail(42+stage,x,y,got,want);}
 R[ctr]+=921600;
}
static void rect(unsigned a,unsigned t,unsigned b,unsigned h,unsigned c){
 XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,1280,720}};
 float xy[6][2]={{a,t},{b,t},{a,h},{b,t},{b,h},{a,h}};D3DTLVERTEX v[6];
 for(unsigned k=0;k<6;++k)v[k]=(D3DTLVERTEX){xy[k][0],xy[k][1],0.5f,1,c,0,0,0};REQ(xbox_NvDrawTL(v,6,&s,NULL),10);
}
int main(void){
 R[MGC]=0x48445348;R[VER]=1;R[PHASE]=0x4c495645;R[ENC]=XVideoGetEncoderSettings();REQ(R[ENC]&VIDEO_MODE_720P,1);
 xbox_HdSetDomain(false);REQ(modern_Init(640,480,32,0,0,1,0),2);R[INIT]=1;REQ(!xbox_HdIsMission()&&xbox_hd_shell_reset_count==1&&!xbox_hd_shell_reset_domain,3);
 for(unsigned pass=0;pass<2;++pass){
  bpp=pass?16:32;REQ(modern_SetMode(640,480,bpp,0,0,1),4);
  unsigned reset_before=xbox_hd_shell_reset_count;xbox_HdSetDomain(true);REQ(!xbox_HdIsMission()&&!modern_SetMode(1280,720,bpp,0,0,1)&&!xbox_HdIsMission(),5);
  REQ(modern_SetMode(640,480,bpp,0,0,1)&&xbox_HdIsMission()&&xbox_hd_shell_reset_count==reset_before+1&&xbox_hd_shell_reset_domain==1,6);++R[MODES];
  REQ(xbox_NvBeginPicture(1,true,rgb32(0)),7);rect(70,129,1194,542,rgb32(1));rect(3,22,4,698,rgb32(3));rect(1276,22,1277,698,rgb32(3));
  for(unsigned x=826;x<857;x+=2)rect(x,503,x+1,549,rgb32(2));
  REQ(xbox_NvEndExtra(),9);modern_Flip();REQ(xbox_NvHdQuiesce(),11);++R[FLIGHTS];pixels(0,TOP_PIX,false,3);
  HalFrameBufferInfo fb;REQ(modern_LockFrameBuffer(0,&fb),12);++R[LOCKS];REQ(fb.width==640&&fb.height==480&&fb.bpp==bpp&&fb.pitch==640*bpp/8,13);
  for(unsigned y=0;y<480;++y)for(unsigned x=0;x<640;++x){
    unsigned n=y*640+x,w=base_pixel(160+xbox_HdLogicalCenter(x),xbox_HdLogicalCenter(y));unsigned k=edit_k(x,y);
    unsigned want=bpp==16?pack(w):(w&0xffffff);unsigned got=bpp==16?((uint16_t*)fb.pixels)[n]:((uint32_t*)fb.pixels)[n];
    if(got!=want)fail(14,x,y,got,want);if(k){if(bpp==16)((uint16_t*)fb.pixels)[n]=pack(rgb32(k));else((uint32_t*)fb.pixels)[n]=rgb32(k);++R[EDITED];}
  }R[LOGICAL_PIX]+=640*480;if(bpp==32)((uint32_t*)fb.pixels)[330*640+450]|=0xfe000000; // ignored alpha must not replace native texels
  REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),15);pixels(1,EDIT_PIX,false,3);
  REQ(modern_LockFrameBuffer(0,&fb),16);++R[LOCKS];REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),17);++R[NOOP_WRITES];pixels(2,REPAINT_PIX,false,3);
  REQ(modern_LockFrameBuffer(1,&fb),18);++R[LOCKS];if(bpp==16)((uint16_t*)fb.pixels)[10]=0xffff;else((uint32_t*)fb.pixels)[10]=0xffffffff;
  REQ(modern_UnlockFrameBuffer()&&xbox_NvHdQuiesce(),19);pixels(0,BACK_PIX,true,0);
  reset_before=xbox_hd_shell_reset_count;xbox_HdSetDomain(false);REQ(xbox_HdIsMission(),20);REQ(modern_SetMode(640,480,bpp,0,0,1)&&!xbox_HdIsMission()&&xbox_hd_shell_reset_count==reset_before+1&&!xbox_hd_shell_reset_domain,21);pixels(3,MARGINS_PIX,false,3);
  pixels(0,BACK_PIX,true,0);
 }
 XboxHdPresentStats h=xbox_NvHdStats();R[SHOW]=h.issued;R[RETIRE]=h.retired;R[COPY]=h.native_copy;R[FULL]=h.whole_remap;R[MAXP]=h.max_pending;
 REQ(h.issued==h.retired&&h.issued>=8&&h.max_pending==1,24);modern_Shutdown();pb_present_ring_receipt r;REQ(pb_get_present_ring_receipt(&r)&&!r.running,25);
 R[CLOSED]=1;R[PHASE]=0x50415353;for(;;)Sleep(1000);
}
