// Original mapper vs independently compiled ordinary and validation-only specializations.
#include <stdio.h>
#if defined(RS3D_PREFLIGHT_GUEST)
#include <windows.h>
#endif
#include <stdint.h>
extern volatile uint32_t xbox_preflight_receipt[20];
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "xbox/modern_state.h"
bool xbox_ModernStateOriginal(const ModernDraw *,XboxNvState *);
static unsigned n,valid,refusals,absent;static uint32_t rng=0x4abc583u;
static void different(unsigned line){
#if defined(RS3D_PREFLIGHT_GUEST)
 xbox_preflight_receipt[17]=n;xbox_preflight_receipt[18]=line;xbox_preflight_receipt[15]=0x4641494cu;for(;;)Sleep(1000);
#else
 fprintf(stderr,"state mismatch, record %u line %u\n",n,line);abort();
#endif
}
static uint32_t next(void){rng=rng*1664525u+1013904223u;return rng;}
static void chk(const ModernDraw *d){XboxNvState a,b;memset(&a,0xa5,sizeof a);memset(&b,0xa5,sizeof b);
 bool ref=xbox_ModernStateOriginal(d,&a);if(xbox_ModernState(d,&b)!=ref||memcmp(&a,&b,sizeof a))different(__LINE__);
 for(unsigned has=0;has<2;has++){bool expected=ref&&(has||(a.color==XBOX_NV_VERTEX&&a.alpha==XBOX_NV_VERTEX));if(xbox_ModernStatePreflight(d,has)!=expected)different(__LINE__);absent+=!has&&ref&&!expected;}
 if(xbox_ModernStateOriginal(d,NULL)||xbox_ModernState(d,NULL))different(__LINE__);n++;valid+=ref;refusals+=!ref;}
int rs3d_preflight_validate(void){const uint64_t z[]={0,BGFX_STATE_DEPTH_TEST_LESS,BGFX_STATE_DEPTH_TEST_LEQUAL,BGFX_STATE_DEPTH_TEST_ALWAYS};const uint64_t mix[]={0,BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA,BGFX_STATE_BLEND_INV_SRC_ALPHA),BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_ONE)};const uint64_t cull[]={0,BGFX_STATE_CULL_CW,BGFX_STATE_CULL_CCW};const uint64_t wr[]={BGFX_STATE_WRITE_R,BGFX_STATE_WRITE_G,BGFX_STATE_WRITE_B,BGFX_STATE_WRITE_A,BGFX_STATE_WRITE_Z};const uint32_t sample[]={0,BGFX_SAMPLER_U_CLAMP,BGFX_SAMPLER_V_CLAMP,BGFX_SAMPLER_POINT};chk(NULL);
#if defined(RS3D_PREFLIGHT_GUEST)
 const unsigned groups=65536;
#else
 const unsigned groups=262144;
#endif
 for(unsigned i=0;i<groups;i++){
  ModernDraw d={0};d.texture=i%17;d.state=z[(i>>2)&3]|mix[(i>>4)%3]|cull[(i>>7)%3];for(unsigned b=0;b<5;b++)if(i&(1u<<b))d.state|=wr[b];d.sampler=sample[(i>>8)&3]|sample[(i>>12)&3];d.colorSource=i%3;d.alphaSource=(i>>3)%3;d.dropAlpha0=(i>>1)&1;d.fog=(i>>2)&1;d.fogColor=next();d.scissor[0]=next()%640;d.scissor[1]=next()%480;d.scissor[2]=1+next()%(640-d.scissor[0]);d.scissor[3]=1+next()%(480-d.scissor[1]);chk(&d);
  for(unsigned k=0;k<2;k++){ModernDraw q=d;unsigned x=next();switch((i+k)%16){case 0:q.state^=UINT64_C(1)<<(x%64);break;case 1:q.sampler^=1u<<(x%32);break;case 2:q.colorSource=x>>24;break;case 3:q.alphaSource=x>>24;break;case 4:q.dropAlpha0=x>>24;break;case 5:q.fog=x>>24;break;case 6:q.shadowed=x>>24;break;case 7:q.shiny=x>>24;break;case 8:q.scissor[(x>>5)&3]=x>>16;break;case 9:q.scissor[2]=0;break;case 10:q.scissor[3]=0;break;case 11:q.texture=UINT16_MAX;break;case 12:q.state=(q.state&~BGFX_STATE_DEPTH_TEST_MASK)|(((uint64_t)x<<4)&BGFX_STATE_DEPTH_TEST_MASK);break;case 13:q.state=(q.state&~BGFX_STATE_BLEND_MASK)|(((uint64_t)x<<12)&BGFX_STATE_BLEND_MASK);break;case 14:q.state=(q.state&~BGFX_STATE_CULL_MASK)|(((uint64_t)x<<36)&BGFX_STATE_CULL_MASK);break;default:q.first=x;q.count=~x;q.fogColor=~x;break;}chk(&q);}
 }
 xbox_preflight_receipt[1]=n;xbox_preflight_receipt[2]=valid;xbox_preflight_receipt[3]=refusals;xbox_preflight_receipt[4]=absent;xbox_preflight_receipt[5]=2*n;
 return !(valid&&refusals&&absent);
}
