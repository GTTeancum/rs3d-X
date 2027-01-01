// Same-image, donor-free differential for the actual native six-plane clipper.
// Both copies are built with identical flags apart from lazy byte-channel unpack.
// Preserve complete TL output (including untouched tail), result/count, input,
// per-call path/plane counters and Intel x87/SSE sticky exception status.
#include "xbox/modern_clip.h"
#include "xbox/clip_path_counts.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#if defined(RS3D_CLIP_COLOR_HOST)
#include <stdio.h>
#else
#include <windows.h>
#endif

extern bool clipCanonical(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern bool clipDeferred(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern XboxClipPathCounts countsCanonical(void);
extern XboxClipPathCounts countsDeferred(void);
volatile uint32_t xbox_clip_color_receipt[16];
static void wrmx(uint32_t v){__asm__ volatile("ldmxcsr %0"::"m"(v):"memory");}
static uint32_t rdmx(void){uint32_t v;__asm__ volatile("stmxcsr %0":"=m"(v)::"memory");return v;}
static uint16_t rdcw(void){uint16_t v;__asm__ volatile("fnstcw %0":"=m"(v)::"memory");return v;}
static void wrcw(uint16_t v){__asm__ volatile("fldcw %0"::"m"(v):"memory");}
static void reset_status(uint32_t mx){__asm__ volatile("fnclex":::"memory");wrmx(mx);}
static uint32_t status(void){uint16_t v;__asm__ volatile("fnstsw %0":"=am"(v)::"memory");return ((v&63u)<<8)|(rdmx()&63u);}
static uint32_t seed=0x793c015fu;
static uint32_t random_u(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static float unit(void){return (float)(random_u()&65535u)*(1.0f/65536.0f);}
static void putbits(float *p,uint32_t u){memcpy(p,&u,4);}
static void outside(ModernVert *v,unsigned plane,bool boundary){
    switch(plane){
       case 0:v->tl.sz=boundary?0.0f:-0.625f;break;
       case 1:v->tl.sz=boundary?1.0f:1.625f;break;
       case 2:v->tl.sx=boundary?-1.0f:-1.625f;break;
       case 3:v->tl.sx=boundary?1.0f:1.625f;break;
       case 4:v->tl.sy=boundary?-1.0f:-1.625f;break;
       default:v->tl.sy=boundary?1.0f:1.625f;break;
    }
}
static void make_case(unsigned i,ModernDraw *d,ModernVert v[3]){
    static const float x[3]={-0.3125f,0.4375f,-0.0625f};
    static const float y[3]={-0.4375f,-0.3125f,0.4375f};
    const unsigned kind=i%64,rot=(i/64)%3;
    memset(d,0,sizeof *d);memset(v,0,sizeof(ModernVert)*3);
    d->clipSpace=1;d->pixel[0]=d->pixel[1]=320;d->pixel[2]=d->pixel[3]=240;
    d->fog=(i/64)&1;d->fogZ[0]=0.25f;d->fogZ[1]=(i&1)?782.125f:311.5f;
    for(unsigned j=0;j<3;++j){
       v[j].row=-1.0f;v[j].tl.sx=x[j];v[j].tl.sy=y[j];v[j].tl.sz=0.5f;
       v[j].tl.rhw=1;v[j].tl.tu=unit();v[j].tl.tv=-unit();
       v[j].tl.color=random_u();v[j].tl.specular=random_u();
    }
    // A cyclic permutation of all 256 values in each original color channel.
    unsigned c=i&255u;
    v[rot].tl.color=c|(((c+67)&255u)<<8)|(((c+155)&255u)<<16)|(((c+209)&255u)<<24);
    if(kind<24){
       unsigned plane=kind%6,shape=kind/6,n=shape>=2?3:shape+1;
       for(unsigned j=0;j<n;++j)outside(&v[(j+rot)%3],plane,shape==3);
    }else if(kind<30){
       for(unsigned j=0;j<3;++j){unsigned k=(j+rot)%3;v[j].tl.sx=(float)((int)k-1)*2.375f;
          v[j].tl.sy=k==1?-1.8125f:k==2?1.9375f:0.25f;v[j].tl.sz=k==1?1.125f:k==2?-0.0625f:0.5f;}
       if(kind&1){ModernVert tmp=v[0];v[0]=v[2];v[2]=tmp;}
    }else if(kind<=31){
       d->clipSpace=0;if(kind==31)v[rot].tl.rhw=-0.125f;
    }else if(kind<=44){
       static const uint32_t special[] = {0x7f800000,0xff800000,0x7fc12345,0x7f800001,0xff812345,
          0x80000000,0,1,0x80000001,0x7fffff,0x807fffff,0x7f7fffff,0xff7fffff};
       uint32_t bits=special[(i/64)%(sizeof special/sizeof *special)];
       float *target=NULL;switch(kind-32){
       case 0:target=&v[rot].tl.sx;break;case 1:target=&v[rot].tl.sy;break;
       case 2:target=&v[rot].tl.sz;break;case 3:target=&v[rot].tl.rhw;break;
       case 4:target=&v[rot].tl.tu;break;case 5:target=&v[rot].tl.tv;break;case 6:target=&v[rot].row;break;
       case 7:target=&d->pixel[(i/64)%4];break;case 8:target=&d->depth[0];break;case 9:target=&d->depth[1];break;
       case 10:d->fog=1;target=&d->fogZ[0];break;case 11:d->fog=1;target=&d->fogZ[1];break;
       default:d->fog=1;target=&d->fogZ[3];break;}putbits(target,bits);
    }else if(kind==45){
       switch((i/64)%3){case 0:d->shadowed=1;break;case 1:d->shiny=1;break;default:d->clipSpace=2;}
    }else if(kind>=50){
       d->depth[0]=(i/64)&1?1.0008f:0.0f;d->depth[1]=0.125f;
       for(unsigned j=0;j<3;++j){float w=0.03125f+unit()*16,extent=kind<57?0.9375f:3.25f;
          v[j].tl.sx=(unit()*2-1)*w*extent;v[j].tl.sy=(unit()*2-1)*w*extent;
          v[j].tl.sz=unit()*1.375f-0.125f;v[j].tl.rhw=w;}
       if(kind==63){unsigned sub=(i/64)&3;
         if(!sub)v[rot].tl.rhw=0;
         else if(sub==1)v[rot].tl.rhw=-1;
         else if(sub==2){v[rot].tl.sz=0;putbits(&v[rot].tl.rhw,1);}
         else {putbits(&d->pixel[2],0x7f7fffff);putbits(&v[rot].tl.sy,0x7f7fffff);}}
    }
}
typedef struct Guarded {uint32_t before[4];D3DTLVERTEX v[XBOX_MODERN_CLIPPED_MAX];uint32_t after[4];} Guarded;
static int check(unsigned i,uint32_t mx){
   ModernDraw d,ds;ModernVert v[3],vs[3];Guarded a,b;
   uint32_t na=0xa0167faau,nb=na;const unsigned kind=i%64;
   make_case(i,&d,v);memcpy(&ds,&d,sizeof d);memcpy(vs,v,sizeof v);
   memset(&a,0xc5,sizeof a);memset(&b,0xc5,sizeof b);
   // Reset only sticky exception flags. Root/guest controls are restored on exit.
   reset_status(mx);
   bool okA=clipCanonical(kind==46?NULL:&d,kind==47?NULL:v,kind==48?NULL:a.v,kind==49?NULL:&na);
   uint32_t sA=status();XboxClipPathCounts ca=countsCanonical();
   if(memcmp(&d,&ds,sizeof d)||memcmp(v,vs,sizeof v))return 1;
   reset_status(mx);
   bool okB=clipDeferred(kind==46?NULL:&d,kind==47?NULL:v,kind==48?NULL:b.v,kind==49?NULL:&nb);
   uint32_t sB=status();XboxClipPathCounts cb=countsDeferred();
   if(memcmp(&d,&ds,sizeof d)||memcmp(v,vs,sizeof v))return 2;
   if(okA!=okB||na!=nb)return 3;
   if(memcmp(&a,&b,sizeof a))return 4;
   if(memcmp(&ca,&cb,sizeof ca))return 5;
   if(sA!=sB)return 6;
   for(unsigned k=0;k<4;++k)if(a.before[k]!=0xc5c5c5c5||a.after[k]!=0xc5c5c5c5)return 7;
   if(!okA){
      if(na!=0xa0167faau||ca.inside||ca.screen||ca.fallback)return 8;
   }else if(na>XBOX_MODERN_CLIPPED_MAX||na%3||ca.inside+ca.screen+ca.fallback!=1)return 9;
   // Directed cases require the real six-plane path, not only matching refusal.
   if(kind<12){if(!okA||!ca.fallback||!ca.cuts||na<3)return 10;xbox_clip_color_receipt[11]|=1u<<(kind%6);}
   else if(kind<18){if(!okA||!ca.empty||na)return 11;xbox_clip_color_receipt[12]|=1u<<(kind%6);}
   else if(kind<24){if(!okA||!ca.inside||na!=3)return 12;}
   if(kind==30&&(!okA||!ca.screen||na!=3))return 13;
   if(kind==31&&okA)return 14;
   ++xbox_clip_color_receipt[1];xbox_clip_color_receipt[2]+=ca.screen;xbox_clip_color_receipt[3]+=ca.inside;
   xbox_clip_color_receipt[4]+=ca.fallback;xbox_clip_color_receipt[5]+=ca.empty;xbox_clip_color_receipt[6]+=!okA;
   xbox_clip_color_receipt[7]+=okA?na:0;xbox_clip_color_receipt[8]+=ca.planes;
   xbox_clip_color_receipt[9]+=ca.edges;xbox_clip_color_receipt[10]+=ca.cuts;
   return 0;
}
int main(void){
   const uint32_t saved_mx=rdmx();const uint16_t saved_cw=rdcw();unsigned err=0;
   xbox_clip_color_receipt[0]=0x43434c52;
   for(unsigned mode=0;mode<8&&!err;++mode){
      // Preserve unsupported DAZ/other bits, explicitly mask SSE/x87 traps.
      const uint32_t mx=((saved_mx|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
      wrcw((uint16_t)(((saved_cw|63u)&~0xc00u)|((mode&3u)<<10)));
      reset_status(mx);
      for(unsigned i=0;i<2048;++i){
         err=(unsigned)check(i,mx);
         if(err){xbox_clip_color_receipt[14]=((mode*2048u+i+1u)<<8)|err;break;}
      }
      if(!err)xbox_clip_color_receipt[13]|=1u<<mode;
   }
   __asm__ volatile("fnclex":::"memory");wrcw(saved_cw);wrmx(saved_mx);
   if(!err&&(xbox_clip_color_receipt[11]!=63||xbox_clip_color_receipt[12]!=63||xbox_clip_color_receipt[13]!=255))err=15;
   xbox_clip_color_receipt[15]=err?0x4641494c:0x50415353;
#if defined(RS3D_CLIP_COLOR_HOST)
   printf("%s",err?"FAIL":"PASS");
   for(unsigned j=0;j<16;++j)printf(" %u",xbox_clip_color_receipt[j]);puts("");
#else
   for(;;)Sleep(1000);
#endif
   return err?1:0;
}
