// Donor-free; paired restored controls/status/stack and guarded exact TL rows.
#include "xbox/inside_position_reuse.h"
#include <stdint.h>
#include <string.h>
#ifdef RS3D_XIP_HOST
#include <stdio.h>
#else
#include <windows.h>
#endif
typedef struct __attribute__((aligned(16))) { uint8_t raw[512]; } Snap;
typedef struct {uint32_t lead[4];D3DTLVERTEX v[XBOX_MODERN_CLIPPED_MAX];uint32_t tail[4];} Guard;
static unsigned cases,accepted,declined,rows,hist[2][8],fails,first,stale_checks,masked_controls,early_clean,expect_early,arm;
#ifdef RS3D_XIP_DUAL
bool xbox_InsidePositionHooked(XboxInsidePositionRun*,const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
#endif
volatile uint32_t xbox_inside_position_receipt[20];
void xip_strict_note(unsigned mask,unsigned inside){if(mask<8&&inside<2)++hist[inside][mask];else ++fails;}
static uint16_t load16(const uint8_t* p){uint16_t z;__builtin_memcpy(&z,p,2);return z;}
static uint32_t load32(const uint8_t* p){uint32_t z;__builtin_memcpy(&z,p,4);return z;}
static __attribute__((noinline)) void save(Snap*s){__asm__ volatile("fxsave %0":"=m"(*s)::"memory");}
static __attribute__((noinline)) void restore(const Snap*s){__asm__ volatile("fxrstor %0"::"m"(*s):"memory","st","st(1)","st(2)","st(3)","st(4)","st(5)","st(6)","st(7)","xmm0","xmm1","xmm2","xmm3","xmm4","xmm5","xmm6","xmm7"
#ifdef __x86_64__
,"xmm8","xmm9","xmm10","xmm11","xmm12","xmm13","xmm14","xmm15"
#endif
);}
static Snap initial;
static void baseenv(Snap* e,uint32_t mx,unsigned rounding,unsigned occupied){uint16_t cw=(uint16_t)((load16(initial.raw)|63u)&~0xc00u);cw|=(uint16_t)((rounding&3u)<<10);__asm__ volatile("fninit; fldcw %0; ldmxcsr %1"::"m"(cw),"m"(mx):"memory");if(occupied)__asm__ volatile("fld1; fchs; ftst":::"st","memory");save(e);restore(&initial);}
static unsigned sig(const Snap*a,const Snap*b){
    if(load16(a->raw)!=load16(b->raw))return 1;if(load16(a->raw+2)!=load16(b->raw+2))return 2;if(a->raw[4]!=b->raw[4])return 3;if(load32(a->raw+24)!=load32(b->raw+24))return 4;
    unsigned top=(load16(a->raw+2)>>11)&7u;for(unsigned i=0;i<8;i++)if((a->raw[4]&(1u<<((top+i)&7u)))&&memcmp(a->raw+32+16*i,b->raw+32+16*i,10))return 5;return 0;
}
static void bits(float*d,uint32_t v){__builtin_memcpy(d,&v,4);}
static void one(XboxInsidePositionRun* r,ModernDraw*d,ModernVert v[3],const Snap* env){Guard a,b;Snap fa,fb;uint32_t na=0x45678432u,nb=na;memset(&a,0xb7,sizeof a);memset(&b,0xb7,sizeof b);restore(env);bool ra=xbox_ModernClipTriangle(d,v,a.v,&na);save(&fa);restore(env);bool rb=
#ifdef RS3D_XIP_DUAL
arm?xbox_InsidePositionHooked(r,d,v,b.v,&nb):
#endif
xbox_InsidePositionForRun(r,d,v,b.v,&nb);save(&fb);restore(&initial);++cases;unsigned why=sig(&fa,&fb);if(expect_early){if((load32(fa.raw+24)|load32(fb.raw+24))&8u)why=6;else ++early_clean;}if(ra!=rb||na!=nb||memcmp(&a,&b,sizeof a)||why){if(!fails){first=cases;
#ifdef RS3D_XIP_HOST
fprintf(stderr,"first=%u result=%d/%d n=%u/%u bytes=%d fenv reason=%u canonical SW/MX=%04x/%08x candidate=%04x/%08x\n",cases,ra,rb,na,nb,memcmp(&a,&b,sizeof a),why,load16(fa.raw+2),load32(fa.raw+24),load16(fb.raw+2),load32(fb.raw+24));
#endif
}++fails;}if(ra){++accepted;rows+=na;}else ++declined;}
static ModernVert vertex(unsigned i,unsigned set){ModernVert z={0};z.row=-1;z.tl=(D3DTLVERTEX){.sx=(float)((i*3+set)%13-0)*.03515625f,.sy=(float)((i*7+set)%17)*.02734375f,.sz=0.37f+(float)(i%3)*.03125f,.rhw=1.89f+(float)((i+set)%4)*.125f,.color=0xaca83216u+i*5432u,.specular=0xfb00002fu,.tu=(float)i/23.0f,.tv=(float)(i+set)/19.0f};return z;}
static void run(void){save(&initial);uint32_t supported=load32(initial.raw+28);if(!supported)supported=0xffbfu;for(unsigned mode=0;mode<16;mode++){if((mode&4)&&!(supported&0x40))continue;if((mode&8)&&!(supported&0x8000))continue;uint32_t mx=0x1f80u|((mode&3u)<<13)|((mode&4)?64u:0)|((mode&8)?0x8000u:0);Snap clear,mark,occupied;baseenv(&clear,mx,mode,0);baseenv(&mark,mx|63u,mode,0);baseenv(&occupied,mx|63u,mode,1);XboxInsidePositionRun r={0};ModernDraw d={0};d.clipSpace=1;d.pixel[0]=d.pixel[1]=360.5f;d.pixel[2]=d.pixel[3]=200.5f;d.depth[0]=0.9f;d.depth[1]=0.5f;d.fog=1;d.fogZ[0]=.19f;d.fogZ[1]=774.3125f;
for(unsigned j=0;j<220;++j){ModernVert v[3];unsigned bank=(j/11)%4;for(unsigned i=0;i<3;i++){v[i]=vertex((j%5+i)%8,bank);v[i].tl.color+=j*1447;v[i].tl.specular=j;v[i].tl.tu+=(float)j/91.0f;v[i].tl.tv-=(float)j/172.0f;}if(j%17==8)v[0].tl.sx=-5.0f;if(j%23==12)v[1].tl.sy=19.25f;if(j%31==18)for(unsigned i=0;i<3;i++)v[i].tl.sx=14.0f;if(j%37==23)bits(&v[1].tl.tu,0x7f800001u);if(j%41==12)v[2].row=0;if(j%43==15){bits(&v[0].tl.sx,0x80000000u);bits(&v[0].tl.sy,1u);}if(j%113==14)r.generation=0;const Snap*e=(j%29==19)?&clear:(j%9==5)?&occupied:&mark;one(&r,&d,v,e);}
// Same eligible triangle across cleared sticky, all sticky, altered fog and changed current UV/color.
ModernVert v[3]={vertex(0,4),vertex(3,1),vertex(6,2)};r.generation=0;one(&r,&d,v,&mark);one(&r,&d,v,&mark);one(&r,&d,v,&clear);one(&r,&d,v,&occupied);d.fogZ[0]+=.25f;v[2].tl.tu=.995f;v[1].tl.color^=0xdb427131u;one(&r,&d,v,&mark);++stale_checks;
// A finite huge W rejected by early planes must not speculatively overflow the unused right/bottom product.
for(unsigned side=0;side<4;side++){d=(ModernDraw){0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;for(unsigned i=0;i<3;i++){v[i]=vertex(i,0);bits(&v[i].tl.rhw,0x7cffffffu);v[i].tl.sz=side==0?-.5f:side==1?1.5f:.5f;v[i].tl.sx=side==2?-1.f:.5f;v[i].tl.sy=side==3?-1.f:.5f;}r.generation=0;one(&r,&d,v,&clear);}
// Adversarial rejected corner in EVERY position, with earlier ordinary corners
// on the rejecting plane. In the real clipped loop there is no cut: those
// boundary distances are exactly zero. The huge W is removed before 1280*W
// or 720*W can execute. This detects speculation even on the *third* corner.
Snap plane_start;baseenv(&plane_start,mx|0x20u,mode,0);
for(unsigned which=0;which<3;which++)for(unsigned side=0;side<3;side++){
    d=(ModernDraw){0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;
    for(unsigned i=0;i<3;i++){v[i]=vertex(i,0);v[i].tl.rhw=1;v[i].tl.sx=side==2?0.0f:(float)(i+1);v[i].tl.sy=(float)(i+1);v[i].tl.sz=side==0?0.f:side==1?1.f:.5f;}
    r.generation=0;one(&r,&d,v,&plane_start);bits(&v[which].tl.rhw,0x7cffffffu);
    v[which].tl.sz=side==0?-.5f:side==1?1.5f:.5f;
    if(side==2)v[which].tl.sx=-1.f;expect_early=1;one(&r,&d,v,&plane_start);expect_early=0;
}
// A safe call with unmasked overflow must use the exact normal symbol.
Snap unmasked=clear;uint32_t unmx=mx&~0x400u;uint16_t uncw=(uint16_t)(load16(unmasked.raw)&~8u);__builtin_memcpy(unmasked.raw,&uncw,2);__builtin_memcpy(unmasked.raw+24,&unmx,4);d=(ModernDraw){0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;for(unsigned i=0;i<3;i++)v[i]=vertex(i,0);one(&r,&d,v,&unmasked);++masked_controls;
}restore(&initial);}
int main(void){run();
#ifdef RS3D_XIP_DUAL
    arm=1;run();
#endif
unsigned partial=0;for(unsigned m=1;m<7;m++)partial+=hist[1][m];
#ifdef RS3D_XIP_HOOKED
if(!partial||!hist[1][7]||!hist[0][0])++fails;
#endif
volatile uint32_t*x=xbox_inside_position_receipt;x[1]=fails;x[2]=first;x[3]=cases;x[4]=accepted;x[5]=declined;x[6]=rows;x[7]=partial;x[8]=hist[1][7];x[9]=hist[0][0];x[10]=stale_checks;x[11]=masked_controls;x[12]=0x50535332u;x[13]=early_clean;x[19]=fails?0:0x50415353u;__asm__ volatile("":::"memory");x[0]=0x58495031u;
#ifdef RS3D_XIP_HOST
printf("%s strict fenv/output: %u cases %u accepted %u refused %u TL rows; partial %u full %u fallback %u failures %u\n",fails?"FAIL":"PASS",cases,accepted,declined,rows,partial,hist[1][7],hist[0][0],fails);return fails?1:0;
#else
for(;;)Sleep(1000);return 0;
#endif
}
