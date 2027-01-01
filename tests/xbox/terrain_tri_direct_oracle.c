// Private donor-free, ordinary (uninstrumented) producer comparison; build as two binaries.
// Linux x86_64 host signal fixtures can observe a genuine synchronous FP trap, including
// queue/base fields already committed before the fault. No replacement allocator or callback.
#define _GNU_SOURCE 1
#if !defined(__linux__) || !defined(__x86_64__)
#error This optional direct fault oracle requires a Linux x86-64 host ABI.
#endif
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <fenv.h>
#include <ucontext.h>
#include <xmmintrin.h>
#include "bgfx_glue/modern_exec.c"
#undef lrint
#undef lrintf
unsigned char re_image[0x400000] __asm__("re_image");
D3DState g_menuScaleD3D;ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};WorldMap world_hmap;
long xbox_lrintf(float f){return lrintf(f);}long xbox_lrint(double f){return lrint(f);}
int modern_TexColor(u16 t,f32 u,f32 v,f32 c[3]){(void)t;(void)u;(void)v;c[0]=c[1]=c[2]=0;return 1;}
f32 World_GetHeight(f32 x,f32 z,void*c,void*d){(void)x;(void)z;(void)c;(void)d;return 0;}
static sigjmp_buf env;
static volatile sig_atomic_t armed,switched,trap,trap_mx,trap_sw;
static void on_fpe(int sig,siginfo_t *i,void *up) {
    if(sig!=SIGFPE || !armed)_Exit(63);
    ucontext_t *u=up;trap=i->si_code;trap_mx=u->uc_mcontext.fpregs->mxcsr;
    trap_sw=u->uc_mcontext.fpregs->swd;switched=1;armed=0;siglongjmp(env,1);
}
static void die(const char*s){fprintf(stderr,"%s\n",s);exit(1);}
static void emit(const void*p,size_t n){if(fwrite(p,1,n,stdout)!=n)die("write");}
static void word(uint32_t w){emit(&w,sizeof w);}
static float fbits(uint32_t x){float v;memcpy(&v,&x,4);return v;}
static const uint32_t bits[]={0,0x80000000,1,0x80000001,0x7fffff,0x807fffff,0x800000,0x80800000,
    0x3f800000,0xbf800000,0x3f7fffff,0x3f800001,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc23456,0x7f812345,0xff812345};
static TerrainBaseKeys base;
static u16 idx[3]={0,1,2};
static volatile u32 actual_count=3;
static volatile u8 actual_gouraud=1;
static unsigned passes,traps,admit,reject,short_clean,late_bad,guarded,invalid,overflow,inexact,preseed,extended;
static void seed(unsigned kind,unsigned val,unsigned corner,unsigned repeat)
{
    memset(&g,0,sizeof g);g.cull=(val%3)+1;g.depthScale=1;g.depthNear=.25f;
    g.halfW=320;g.screenX=320;g.halfH=240;g.screenY=240;g.fogOn=val&1;
    g.fogStartZ=.25f;g.fogScale=2;g.uv=(ModernTexScale){.uScale=1,.vScale=1};g.textured=1;
    g.colorSource=2;g.alphaSource=2;g.zTest=1;g.zWrite=1;g.texture=3;g.viewport[2]=640;g.viewport[3]=480;
    memset(s_verts,0,3*sizeof *s_verts);memset(&base,0xa3,sizeof base);base.valid=0;
    memset(s_out,0xcc,9*sizeof *s_out);memset(s_draws,0x99,4*sizeof *s_draws);s_outCount=s_drawCount=0;
    s_polyRow=-1;s_shine=s_rtView=s_frameAo=s_needView=0;s_terrain=1;
    s_lightMode=MODERN_LIGHT_ORIGINAL;s_frameFog=MODERN_FOG_ORIGINAL;s_viewHasCamera=0;
    for(unsigned a=0;a<3;a++){Vert *v=&s_verts[a];v->x=(float)a;v->y=-(float)a;
        v->z=.5f;v->w=1;v->u=.5f;v->v=.125f;v->tl.color=0xdead00a0u+a;v->tl.specular=0x09080006u+a;}
    if(repeat){s_drawCount=1;MakeKey(&s_draws[0]);s_draws[0].depth[0]=g.depthScale;s_draws[0].depth[1]=g.depthNear;
        s_draws[0].clipSpace=1;s_draws[0].pixel[0]=320;s_draws[0].pixel[1]=320.5f;s_draws[0].pixel[2]=240;s_draws[0].pixel[3]=240.5f;
        if(g.fogOn){s_draws[0].fogZ[0]=g.fogStartZ;s_draws[0].fogZ[1]=g.fogScale;}
        s_draws[0].first=0;s_draws[0].count=3;s_outCount=3;++preseed;}
    Vert *v=&s_verts[corner];float special=fbits(bits[val]);
    switch(kind){
    case 0:v->u=special;break;case 1:v->v=special;g.uv.vBias=.5f;break;
    case 2:v->x=special;v->code=OUT_NEAR;break;case 3:v->w=special;v->code=OUT_NEAR;break;
    case 4:g.screenX=special;g.screenY=fbits(bits[(val+3)%20]);break;
    case 5:g.depthScale=special;s_verts[0].code=OUT_NEAR;break;
    case 6:for(unsigned j=0;j<3;j++)s_verts[j].code=OUT_LEFT;v->u=special;g.uv.uScale=fbits(0x7f800000);break;
    case 7:for(unsigned j=0;j<3;j++)s_verts[j].code=OUT_NEAR;v->w=special;break;
    case 8:s_verts[0].code=0;s_verts[1].code=OUT_NEAR;s_verts[1].w=fbits(0x7f812345);break; // skipped invalid compare
    case 9:s_verts[0].code=OUT_LEFT;s_verts[1].code=OUT_NEAR;s_verts[1].w=fbits(0x7f812345);break;
    case 10:v->u=fbits(0x7f7fffff);g.uv.uScale=2;break; // positive overflow
    case 11:v->u=fbits(0x00800000);g.uv.uScale=fbits(0x3eaaaaab);break; // inexact tiny
    case 12:v->u=special;g.uv.uScale=fbits(0x7f800000);g.uv.uBias=0;break;
    case 13:for(unsigned j=0;j<3;j++)s_verts[j].code=OUT_FAR;v->u=fbits(0x7f812345);break;
    case 14:v->u=fbits(0x7f7fffff);g.uv.uScale=2;s_verts[(corner+1)%3].v=fbits(0x7f812345);break;
    default:die("kind");
    }
}
static void invoke(unsigned texture){
#if defined(RS3D_NV2A_TERRAIN_TRI_SPECIALIZE)
    GpuTerrainTri(idx,(u8)texture,&base);
#else
    GpuPolyWithBase(idx,actual_count,(u8)texture,actual_gouraud,&base);
#endif
}
static void one(unsigned kind,unsigned val,unsigned corner,unsigned mode,unsigned unmask,unsigned texture,unsigned repeat)
{
    fesetenv(FE_DFL_ENV);seed(kind,val,corner,repeat);
    trap=switched=trap_mx=trap_sw=0;
    const uint32_t ctl=(0x1f80u&~(unmask<<7)) | ((mode&3u)<<13) | ((mode&4u)<<13) | ((mode&8u)<<3);
    if(sigsetjmp(env,1)==0){
        _mm_setcsr(ctl);armed=1;
        __asm__ volatile("":::"memory");invoke(texture);__asm__ volatile("":::"memory");armed=0;
        trap_mx=_mm_getcsr();unsigned short sw;__asm__ volatile("fnstsw %0":"=am"(sw));trap_sw=sw;
    }
    _mm_setcsr(0x1f80);fesetenv(FE_DFL_ENV);
    ++passes;traps+=switched;invalid+=(trap_mx&1)!=0;overflow+=(trap_mx&8)!=0;inexact+=(trap_mx&32)!=0;
    if(!switched){unsigned old=repeat?3:0;if(s_outCount==old+3){++admit;if(repeat&&s_drawCount==1)++extended;}else if(s_outCount==old)++reject;else die("out bounds");}
    if(kind==8&&((trap_mx&1)||switched))die("absorbing prefix speculated invalid compare");
    if(kind==8)++short_clean;if(kind==9&&(trap_mx&1))++late_bad;
    if(kind==13){if((trap_mx&1)||switched)die("rejected triangle speculated UV math");++guarded;}
    if(s_outCount>9||s_drawCount>4)die("backend bounds");word(kind);word(val);word(corner);word(mode);word(unmask);word(texture);word(repeat);
    word(trap);word(trap_mx);word(trap_sw);word(base.valid);word(base.cull[0]);word(base.cull[1]);
    // Both arrays and their padding are initialized to the same bytes, even
    // when a genuine trap occurs between MakeKey and the original Reserve.
    emit(&base,sizeof base);word(s_outCount);word(s_drawCount);emit(s_out,9*sizeof *s_out);emit(s_draws,4*sizeof *s_draws);
}
int main(void){
    struct sigaction sa={0};sa.sa_sigaction=on_fpe;sa.sa_flags=SA_SIGINFO;sigemptyset(&sa.sa_mask);
    if(sigaction(SIGFPE,&sa,0))die("sigaction");s_verts=calloc(3,sizeof *s_verts);s_out=malloc(9*sizeof*s_out);s_draws=malloc(4*sizeof*s_draws);
    if(!s_verts||!s_out||!s_draws)die("alloc");s_outMax=9;s_drawMax=4;
    for(unsigned mode=0;mode<16;mode++) for(unsigned j=0;j<15;j++) for(unsigned v=0;v<20;v++){
       unsigned k=(j+v+mode)%3;one(j,v,k,mode,0,1,(v&1));one(j,v,k,mode,0,0,!(v&1));
    }
    for(unsigned j=8;j<15;j++) for(unsigned mode=0;mode<16;mode++) for(unsigned k=0;k<3;k++){
       unsigned masks[]={1,8,32,1|8|32};for(unsigned m=0;m<4;m++)one(j,(m*7+1)%20,k,mode,masks[m],1,0);}
    fprintf(stderr,"ordinary cases=%u masked+unmasked traps=%u positiveInvalid=%u positiveOverflow=%u positiveInexact=%u admit=%u reject=%u skippedInvalid=%u reachedInvalid=%u guardedCull=%u preseed=%u extensions=%u\n",
       passes,traps,invalid,overflow,inexact,admit,reject,short_clean,late_bad,guarded,preseed,extended);
    if(!traps||!invalid||!overflow||!inexact||!admit||!reject||!short_clean||!late_bad||!guarded||!preseed||!extended)die("coverage");return 0;
}
