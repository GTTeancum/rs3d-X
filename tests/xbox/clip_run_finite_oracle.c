// Reuse the exact full-packet native submission trace (actual clip, material
// decode, submit; synthetic vertices and external callbacks). Additional cases
// mutate the CURRENT draw from a resolver or a mid-run overflow flush and check
// the complete output, call order, untouched errors and x87/SSE sticky flags.
#define RS3D_HOST_ORACLE 1
#define RS3D_PREFLIGHT_FIXTURE 1
#define xbox_NvDrawTL cliprun_record_draw
#include "modern_submit_parity_fixture.c"
#undef xbox_NvDrawTL
#include "xbox/clip_run.h"
#include "xbox/clip_path_counts.h"
#if defined(RS3D_CLIP_RUN_HOST)
#include <stdio.h>
#else
#include <windows.h>
#endif
extern bool clipCanonical(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern bool clipCandidate(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
extern XboxClipPathCounts countsCanonical(void),countsCandidate(void);
volatile uint32_t xbox_clip_run_receipt[20];
static uint32_t calls[2][2],changes[2],extra_cases,extra_refused,extra_verts,extra_packets,fp_pairs,explicit_cases;
static unsigned hook_stage,hook_op;
static uint32_t rdmx(void){uint32_t v;__asm__ volatile("stmxcsr %0":"=m"(v)::"memory");return v;}
static void wrmx(uint32_t v){__asm__ volatile("ldmxcsr %0"::"m"(v):"memory");}
static uint16_t rdcw(void){uint16_t v;__asm__ volatile("fnstcw %0":"=m"(v)::"memory");return v;}
static void wrcw(uint16_t v){__asm__ volatile("fldcw %0"::"m"(v):"memory");}
static void clearfp(uint32_t mx){__asm__ volatile("fnclex":::"memory");wrmx(mx);}
static uint32_t fpflags(void){uint16_t v;__asm__ volatile("fnstsw %0":"=am"(v)::"memory");return ((v&63u)<<8)|(rdmx()&63u);}
void xbox_TestClipFiniteGate(unsigned reused){++calls[phase][reused!=0];}
static void bits(float *v,uint32_t u){memcpy(v,&u,4);}
static void mutate(void){
  ++changes[phase];ModernDraw *d=draw;
  switch(hook_op){
    case 0:bits(&d->pixel[3],0x7f800000);break;
    case 1:bits(&d->depth[0],0x7f800001);break;
    case 2:d->fog=1;bits(&d->fogZ[0],0xff800000);break;
    case 3:d->fog=0;bits(&d->fogZ[0],0x7f800001);break;  // disabled field
    case 4:bits(&d->depth[1],0x7fc12345);break;
    case 5:d->pixel[2]=-240;break;                         // changed valid input
    case 6:d->clipSpace=0;bits(&d->pixel[1],0x7f800000);break; // screen ignores it
    case 7:d->fog=1;bits(&d->fogZ[3],0x7f800001);break;   // FP rejection still live
    case 8:bits(&d->pixel[0],1);break;                    // subnormal / FTZ
    case 9:bits(&d->depth[1],0x80000000);break;
    case 10:d->fog=1;bits(&d->fogZ[1],0x7fc00057);break;
    case 11:d->pixel[0]=320;break;                        // resolver repairs before clip
  }
}
static const XboxNvTexture *mutating_resolve(uint16_t id,void *ctx){
   const XboxNvTexture *v=resolve(id,ctx);if(hook_stage==1&&ng==1)mutate();return v;
}
bool xbox_NvDrawTL(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
   bool ok=cliprun_record_draw(v,n,s,t);if(hook_stage==2&&nd==1)mutate();return ok;
}
static void extra(unsigned at,unsigned op,uint32_t mx){
   hook_stage=at;hook_op=op;setup(1,N,2);draw[0].colorSource=XBOX_NV_TEXTURE;
   if(op==11&&at==1)bits(&draw[0].pixel[0],0x7f800000);
   ModernDraw start=draw[0],after;XboxModernSubmitStats sa,sb,untouched;
   memset(&sa,0x83,sizeof sa);memset(&sb,0x83,sizeof sb);memcpy(&untouched,&sa,sizeof sa);
   (void)countsCanonical();(void)countsCandidate();
   phase=0;point=used=ng=nd=changes[0]=0;clearfp(mx);
   bool a=rs3d_submit_ref(vert,N,draw,1,mutating_resolve,pool,&sa);
   uint32_t fpa=fpflags();XboxClipPathCounts cp=countsCanonical();unsigned nr=ng,dr=nd;after=draw[0];
   draw[0]=start;phase=1;readat=readv=ng=nd=changes[1]=0;clearfp(mx);
   bool b=rs3d_submit_direct(vert,N,draw,1,mutating_resolve,pool,&sb);
   uint32_t fpb=fpflags();XboxClipPathCounts cq=countsCandidate();++fp_pairs;
   const bool want=op!=0&&op!=1&&op!=2&&op!=4&&op!=7&&op!=10;
   VERIFY(a==want&&b==a&&ng==nr&&nd==dr&&readat==used&&readv==point);
   VERIFY(changes[0]==1&&changes[1]==1&&memcmp(&after,&draw[0],sizeof after)==0);
   VERIFY(!memcmp(&cp,&cq,sizeof cp)&&fpa==fpb&&!memcmp(&sa,&sb,sizeof sa));
   if(!a)VERIFY(!memcmp(&sa,&untouched,sizeof sa));
   if(at==2)VERIFY(dr>0&&trace[1].n>4000);
   ++extra_cases;extra_refused+=!a;extra_verts+=point;extra_packets+=dr;
   hook_stage=0;
}
static void direct_api(void){
    setup(1,6,1);
    for(unsigned test=0;test<12;++test){
       ModernDraw d=draw[0];ModernVert v[3];memcpy(v,vert,sizeof v);
       D3DTLVERTEX a[XBOX_MODERN_CLIPPED_MAX],b[XBOX_MODERN_CLIPPED_MAX];uint32_t na,nb;
       for(unsigned i=0;i<3;++i){
         if(i==1){float *v0=test<4?&d.pixel[test]:test<6?&d.depth[test-4]:test<8?&d.fogZ[test-6]:&v[0].row;
           if(test==6||test==7)d.fog=1;bits(v0,0x7f800001);}
         if(i==2){d=draw[0];memcpy(v,vert,sizeof v);}
         memset(a,0xa7,sizeof a);memset(b,0xa7,sizeof b);na=nb=0xcafe1234u;
         unsigned h0=calls[0][1],h1=calls[1][1];phase=0;bool ca=clipCanonical(&d,v,a,&na);
         phase=1;bool cb=clipCandidate(&d,v,b,&nb);
         VERIFY(ca==(i!=1)&&cb==ca&&na==nb&&!memcmp(a,b,sizeof a)&&calls[0][1]==h0&&calls[1][1]==h1);
         ++explicit_cases;
       }
    }
    // Failed and screen calls must revoke an existing private run proof.
    XboxClipFiniteRun q={0};ModernDraw d=draw[0];ModernVert v[3];memcpy(v,vert,sizeof v);
    D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];uint32_t n=0;phase=1;
    VERIFY(xbox_ClipTriangleForRun(&q,&d,v,out,&n)&&q.validated_draw==&d);
    v[0].row=0;VERIFY(!xbox_ClipTriangleForRun(&q,&d,v,out,&n)&&!q.validated_draw);
    v[0].row=-1;bits(&d.pixel[2],0x7f800000);VERIFY(!xbox_ClipTriangleForRun(&q,&d,v,out,&n)&&!q.validated_draw);
    d=draw[0];VERIFY(xbox_ClipTriangleForRun(&q,&d,v,out,&n)&&q.validated_draw==&d);
    d.clipSpace=0;VERIFY(xbox_ClipTriangleForRun(&q,&d,v,out,&n)&&!q.validated_draw);
}
int main(void){
   const uint32_t orig=rdmx();const uint16_t cw=rdcw();wrcw(cw|63u);clearfp((orig|0x1f80u)&~63u);
   (void)suite();(void)countsCanonical();(void)countsCandidate();
   for(unsigned mode=0;mode<8&&!failed;++mode){
       uint32_t mx=((orig|0x1f80u)&~0xe03fu)|((mode&3u)<<13)|((mode>>2)<<15);
       wrcw((uint16_t)(((cw|63u)&~0xc00u)|((mode&3u)<<10)));clearfp(mx);
       for(unsigned at=1;at<=2;++at)for(unsigned op=0;op<12;++op){
          if(mode>1&&op!=1&&op!=7&&op!=8)continue;
          extra(at,op,mx);
       }
   }
   // Aggregate equality before the private extra token tests with no reference companion.
   VERIFY(!calls[0][1]&&calls[1][0]>0&&calls[1][1]>0&&calls[0][0]==calls[1][0]+calls[1][1]);
   uint32_t nchecks=calls[0][0],rechecks=calls[1][0],reuses=calls[1][1];
   if(!failed)direct_api();__asm__ volatile("fnclex":::"memory");wrcw(cw);wrmx(orig);
   volatile uint32_t *r=xbox_clip_run_receipt;r[0]=0x4352554e;r[1]=casecount;r[2]=parity;r[3]=totalpackets;
   r[4]=extra_cases;r[5]=extra_verts;r[6]=extra_packets;r[7]=extra_refused;r[8]=fp_pairs;
   r[9]=nchecks;r[10]=rechecks;r[11]=reuses;r[12]=explicit_cases;r[13]=largest;r[14]=where;r[15]=failed?0x4641494c:0x50415353;
#if defined(RS3D_CLIP_RUN_HOST)
   printf("%s",failed?"FAIL":"PASS");for(unsigned i=0;i<16;++i)printf(" %u",r[i]);puts("");
#else
   for(;;)Sleep(1000);
#endif
   return failed?1:0;
}
