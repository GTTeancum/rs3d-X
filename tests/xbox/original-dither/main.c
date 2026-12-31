// Independently authored geometry. The original command's C bodies are supplied from the user's tree.
#include <windows.h>
#include <hal/debug.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
#include <bgfx/c99/bgfx.h>
#include <pbkit/pbkit.h>
#include <pbkit/nv_regs.h>
#include <pbkit/outer.h>
#include "xbox/modern_state.h"
#include "hal/hal.h"

extern unsigned int pb_ColorFmt;
static const uint8_t raw[8]={0,1,255,3,0,4,2,0};
static const uint8_t expected[8]={0,1,1,1,0,0,1,0};
static const uint8_t nwrite[8]={1,2,2,2,3,3,4,5};
static const uint8_t nref[8]={1,2,2,3,4,4,5,6};
static unsigned step,armed,refvalue,refcount;
enum { D3DF_FIXED_DEPTH=1,D3DF_FOG=8,D3DF_LINEAR=0x40 };
enum { CULL_NONE=1,CULL_CW=2,CULL_CCW=3 };
enum { BLEND_OFF,BLEND_ALPHA,BLEND_ADD };
static struct {float fixedZ,fixedRhw,zNear,zFar;u32 flags;} g_menuScaleD3D;
ModernOptions g_modernOptions={0};
static void SetRS(u32 state,u32 value){if(state==D3DRS_DITHERENABLE){refvalue=value;refcount++;}}
static void SetTSS(u32 stage,u32 value){(void)stage;(void)value;}
#include "command-slice.inc"

_Static_assert(DLOP_RENDER_MODE==7 && sizeof(HalDLRenderMode)==20 && offsetof(HalDLRenderMode,dither)==1,"original command");
_Static_assert(NV097_SET_DITHER_ENABLE==0x310,"native method");
_Static_assert(NV097_SET_SURFACE_FORMAT_COLOR_LE_A8R8G8B8==8,"actual pbkit color encoding");
volatile uint32_t rs3d_dither_receipt[96];
#define R rs3d_dither_receipt
static void stopped(uint32_t error){
 R[3]=error;__asm__ volatile("sfence":::"memory");R[2]=0x4641494c;debugPrint("RSD1 FAIL %u, step %u\n",error,step);for(;;)Sleep(1000);
}
void observe_encoded_dither(const uint32_t*p){
 if(!armed)return;
 unsigned i=R[10];if (i>=8)stopped(10);
 __asm__ volatile("sfence":::"memory");const volatile uint32_t*v=p;
 R[40+i]=v[0];R[48+i]=v[1];R[56+i]=step;R[10]=i+1;
 if(v[0]!=(1u<<18|NV097_SET_DITHER_ENABLE)||v[1]!=expected[step])stopped(11);
}
static D3DTLVERTEX vert(float x,float y,uint32_t color){return (D3DTLVERTEX){x,y,0.5f,1.f,color,0xff000000,0,0};}
static void box(int x,int y,uint32_t a,uint32_t b,const XboxNvState *s){
 D3DTLVERTEX v[6]={vert(x,y,a),vert(x+48,y,b),vert(x,y+32,a),vert(x+48,y,b),vert(x+48,y+32,b),vert(x,y+32,a)};
 if(!xbox_NvDrawTL(v,6,s,NULL))stopped(12);
 R[12]++;
}
static uint32_t px(const uint32_t*fb,uint32_t pitch,unsigned x,unsigned y){
 return *(const volatile uint32_t*)((const uint8_t*)fb+pitch*y+4*x);
}
static void pixels(const uint32_t*fb,uint32_t pitch,unsigned presented){
 if(!fb||pitch<640*4||pitch%4)stopped(20);
 R[8]=pitch;unsigned endpoints=0,emiss=0,pairs=0,pmiss=0,guards=0,gmiss=0,grad=0,gdiff=0;
 for(unsigned i=0;i<8;i++){
  unsigned x=32+72*i;
  for(unsigned j=0;j<2;j++)for(unsigned dy=8;dy<24;dy++)for(unsigned dx=8;dx<40;dx++){
   unsigned y=64+64*j+dy;uint32_t v=px(fb,pitch,x+dx,y);endpoints++;
   emiss+=v!=(j?0xff00ffff:0xffff0000);
   if(expected[i]){pairs++;pmiss+=v!=px(fb,pitch,32+dx,y);}
  }
  for(unsigned dy=8;dy<24;dy++){guards++;gmiss+=px(fb,pitch,x-4,64+dy)!=0xff000000;}
  if(expected[i])for(unsigned dy=8;dy<24;dy++)for(unsigned dx=8;dx<40;dx++){grad++;gdiff+=px(fb,pitch,x+dx,192+dy)!=px(fb,pitch,32+dx,192+dy);}
 }
 if(!presented){R[14]=endpoints;R[15]=emiss;R[16]=pairs;R[17]=pmiss;R[18]=guards;R[19]=gmiss;R[20]=grad;R[21]=gdiff;R[23]=px(fb,pitch,40,72);R[24]=px(fb,pitch,40,136);}
 else {R[25]=endpoints;R[26]=emiss+pmiss+gmiss;R[27]=gdiff;}
 if(emiss||pmiss||gmiss||endpoints!=8192||pairs!=4096||guards!=128||grad!=2048)stopped(presented?22:21);
}
int main(void){
 R[0]=0x52534431;R[1]=1;R[2]=0x53544152;
 if(!xbox_NvInit()||!xbox_NvBegin(0xff000000))stopped(1);
 R[5]=pb_back_buffer_width();R[6]=pb_back_buffer_height();R[7]=pb_ColorFmt;
 if(R[5]!=640||R[6]!=480||R[7]!=8)stopped(2);
 g.viewport[2]=640;g.viewport[3]=480;g.cull=CULL_NONE;g.zNear=g_menuScaleD3D.zNear=1;g.zFar=g_menuScaleD3D.zFar=100;
 armed=1;XboxNvState first={0};ModernDraw firstkey={0};uint32_t reg0=0;
 for(step=0;step<8;step++){
  R[4]=step;HalDLRenderMode c={.op=DLOP_RENDER_MODE,.dither=raw[step],.flags=0};ExecRenderMode(&c);SetRenderMode(&c);ModernDraw k={0};MakeKey(&k);XboxNvState s={0};
  if(!xbox_ModernState(&k,&s)||refvalue!=expected[step]||refcount!=nref[step]||refvalue!=k.original_dither||refvalue!=s.original_dither)stopped(3);
  R[11]=refcount;R[32+step]=refvalue;
  if(!step){first=s;firstkey=k;}else {XboxNvState t=s;ModernDraw q=k;t.original_dither=0;q.original_dither=0;if(memcmp(&t,&first,sizeof t)||memcmp(&q,&firstkey,sizeof q))stopped(4);}
  int x=32+step*72;box(x,64,0xffff0000,0xffff0000,&s);box(x,128,0xff00ffff,0xff00ffff,&s);box(x,192,0xff204068,0xffd0b086,&s);
  if(R[10]!=nwrite[step])stopped(5);
  uint32_t pitch=0;const uint32_t*fb=xbox_NvReadBack(&pitch);if(!fb||pitch<2560)stopped(6);
  // NV2A 0x400000 PGRAPH aperture + CONTROL_0 offset 0x194c; READ ONLY, after native GPU drain.
  uint32_t reg=VIDEOREG(0x0040194c);R[64+step]=reg;if(((reg>>22)&1)!=expected[step])stopped(7);
  if(!step)reg0=reg;else if((reg^reg0)&~(1u<<22))stopped(8);
 }
 armed=0;uint32_t p=0;const uint32_t*fb=xbox_NvReadBack(&p);pixels(fb,p,0);
 if(!xbox_NvPresent())stopped(9);fb=xbox_NvReadPresented(&p);pixels(fb,p,1);R[22]=1;
 ModernDraw invalid=firstkey;invalid.original_dither=2;XboxNvState output=first;
 if(xbox_ModernState(&invalid,&output)||memcmp(&output,&first,sizeof output))stopped(13);R[13]=1;
 if(R[10]!=5||R[11]!=6||R[12]!=24)stopped(14);
 R[28]=sizeof rs3d_dither_receipt;__asm__ volatile("sfence":::"memory");R[2]=0x50415353;
 debugPrint("RSD1 PASS: five native DITHER packets, eight hardware register reads, 8192 exact endpoint pixels; middle-gradient deltas %u/2048.\n",R[21]);
 for(;;)Sleep(1000);
}
