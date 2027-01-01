// Synthetic ordinary NV2A draws. The reference rasterizes every prefix and the
// candidate must reproduce the complete current+presented image, not just samples.
#include "xbox/nv2a_draw.h"
#include <windows.h>
#include <pbkit/pbkit.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include <stdint.h>
#include <string.h>
enum { W=640,H=480,P=W*H,N=14 };
unsigned scissorVariant;
volatile uint32_t xbox_reuse_receipt[24],xbox_reuse_failure[8];
static uint32_t gold[P],payload[N][96],words[N],seen;
static unsigned step,case_n,mode;
static bool track,force_first;
typedef struct Job { uint16_t r[4];unsigned state; } Job;
static const Job jobs[N]={
 {{13,17,23,21},0},{{13,17,23,21},1},{{13,17,23,21},1},{{13,17,23,21},2},
 {{269,17,23,21},2},{{269,273,23,21},2},{{269,273,279,21},2},{{269,17,279,277},2},
 {{269,17,279,277},3},{{269,17,279,277},4},{{269,17,279,277},4},
 {{269,17,278,277},4},{{269,17,278,276},4},{{2,391,610,80},0}
};
static const uint32_t cols[]={0xffcc6644,0xff4488cc,0xff88cc44,0xffaa4477};
static const uint32_t clear=0xff122542u;
static void bad(unsigned code,unsigned el,unsigned got,unsigned want){
    xbox_reuse_failure[0]=case_n;xbox_reuse_failure[1]=scissorVariant;xbox_reuse_failure[2]=step;
    xbox_reuse_failure[3]=code;xbox_reuse_failure[4]=el;xbox_reuse_failure[5]=got;
    xbox_reuse_failure[6]=want;xbox_reuse_failure[7]=mode;xbox_reuse_receipt[22]=code;
    xbox_reuse_receipt[23]=0x4641494c;for(;;)Sleep(1000);
}
#define OK(x,n) do{if(!(x))bad(n,0,0,1);}while(0)
#define EQ(x,y,n,k) do{unsigned observed_=(x),expected_=(y);if(observed_!=expected_)bad(n,k,observed_,expected_);}while(0)
static bool same(unsigned a,unsigned b){return !memcmp(jobs[a].r,jobs[b].r,8);}
static bool hit(void){return !force_first && step && same(step,step-1) && jobs[step].state==jobs[step-1].state;}
static uint32_t hdr(uint32_t op){return 0x40000u|op;}
void scissorPacket(const uint32_t *a,const uint32_t *e){
 OK(track&&!hit()&&!seen&&a&&e>a&&e-a<=96,1);
 unsigned dw=(unsigned)(e-a);seen=1;bool skip=scissorVariant&&!force_first&&step&&same(step,step-1);
 const uint16_t *r=jobs[step].r;uint32_t h=((uint32_t)(r[0]+r[2]-1)<<16)|r[0],v=((uint32_t)(r[1]+r[3]-1)<<16)|r[1];
 unsigned prefix=dw-(skip?0:34);OK(prefix>0&&prefix<=60&&prefix%2==0,2);
 if(!skip){
   EQ(a[prefix],hdr(NV097_SET_WINDOW_CLIP_TYPE),3,prefix);EQ(a[prefix+1],0,4,prefix+1);
   for(unsigned i=0;i<8;++i){unsigned n=prefix+2+4*i;
    EQ(a[n],hdr(NV097_SET_WINDOW_CLIP_HORIZONTAL+i*4),5,n);EQ(a[n+1],h,6,n+1);
    EQ(a[n+2],hdr(NV097_SET_WINDOW_CLIP_VERTICAL+i*4),7,n+2);EQ(a[n+3],v,8,n+3);
   }
   ++xbox_reuse_receipt[5+scissorVariant];
 }else {++xbox_reuse_receipt[7];xbox_reuse_receipt[8]+=34;}
 // Check every method and parameter outside the window, not merely the final image.
 for(unsigned i=0;i<prefix;i+=2){unsigned op=a[i]&0x1fffu;
  OK(op!=NV097_SET_WINDOW_CLIP_TYPE&&!(op>=NV097_SET_WINDOW_CLIP_HORIZONTAL&&op<NV097_SET_WINDOW_CLIP_VERTICAL+32),9);}
 if(!scissorVariant){words[step]=prefix;memcpy(payload[step],a,prefix*4);}
 else{EQ(words[step],prefix,10,step);for(unsigned i=0;i<prefix;++i)EQ(a[i],payload[step][i],11,i);xbox_reuse_receipt[9]+=prefix;}
}
static void state(XboxNvState *s,unsigned k){
 *s=(XboxNvState){.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15};
 memcpy(s->scissor,jobs[k].r,8);
 switch(jobs[k].state){case 1:s->alpha_test=true;break;case 2:s->blend=XBOX_NV_BLEND_ALPHA;break;
 case 3:s->depth_write=true;s->depth=XBOX_NV_DEPTH_LEQUAL;break;case 4:s->rgba_write_mask=7;s->blend=XBOX_NV_BLEND_ADD;break;}
}
static void draw(unsigned k,bool first,bool negatives){
 step=k;force_first=first;XboxNvState s;state(&s,k);uint32_t c=cols[k%4];
 const float x[6]={0,W,0,W,W,0},y[6]={0,0,H,0,H,H};D3DTLVERTEX v[6];
 for(unsigned i=0;i<6;++i)v[i]=(D3DTLVERTEX){x[i],y[i],.5f,1,c,0,0,0};
 track=true;seen=0;
 if(negatives){
   XboxNvState bads=s;bads.scissor[2]=0;OK(!xbox_NvDrawTL(v,6,&bads,0),12);
   bads=s;bads.scissor[3]=481;OK(!xbox_NvDrawTL(v,6,&bads,0),13);
   bads=s;bads.color=XBOX_NV_TEXTURE;OK(!xbox_NvDrawTL(v,6,&bads,NULL),14);
   float prev=v[5].rhw;v[5].rhw=0;OK(!xbox_NvDrawTL(v,6,&s,0),15);v[5].rhw=prev;
   EQ(seen,0,16,0);xbox_reuse_receipt[16]+=4;
 }
 OK(xbox_NvDrawTL(v,6,&s,NULL),17);EQ(seen,!hit(),18,k);
 if(!seen)++xbox_reuse_receipt[10+scissorVariant];++xbox_reuse_receipt[3+scissorVariant];track=false;
}
static void compare(const uint32_t *buf,uint32_t pitch,bool current){
 OK(buf&&pitch==W*4,19);const volatile uint32_t *p=buf;
 // The first rectangle is separated from all subsequent rectangles and both
 // of its near/far guards. Prove the real reference actually drew inside it.
 EQ(p[0],clear,20,0);EQ(p[P-1],clear,21,P-1);
 EQ(p[16*W+12],clear,22,16*W+12);if(p[27*W+23]==clear)bad(23,27*W+23,p[27*W+23],cols[0]);
 for(unsigned i=0;i<P;++i){uint32_t value=p[i];if(!scissorVariant&&current)gold[i]=value;else EQ(value,gold[i],24,i);}
 xbox_reuse_receipt[current?12:13]+=P;
}
static void display_checks(void){
 uint32_t pitch=0;const uint32_t *a=xbox_NvReadBack(&pitch);compare(a,pitch,true);
 const uint16_t *r=jobs[step].r;uint32_t x=((uint32_t)(r[0]+r[2]-1)<<16)|r[0],y=((uint32_t)(r[1]+r[3]-1)<<16)|r[1];
 // Independent *read-only* PGRAPH latches after the existing native fence:
 // NV_PGRAPH_SETUPRASTER bit31 and all eight X/Y hardware window registers.
 EQ(VIDEOREG(0x00401990u)>>31,0,40,0);
 for(unsigned i=0;i<8;++i){EQ(VIDEOREG(0x00401a44u+4*i),x,41,i);EQ(VIDEOREG(0x00401a64u+4*i),y,42,i);}
 xbox_reuse_receipt[18]+=17;
 unsigned bus=(uint32_t)MmGetPhysicalAddress((void*)a),start=pb_get_vbl_counter();
 OK(xbox_NvPresent(),27);bool selected=false;
 for(unsigned i=0;i<48;++i){unsigned v=pb_get_vbl_counter(),crt=VIDEOREG(0x00600800u)&0x03ffffffu,b=pb_get_vbl_counter();
  if(v==b&&v!=start&&(uint32_t)(v-start)<0x80000000u&&crt==bus){selected=true;break;}
  pb_wait_for_vbl();
 }OK(selected,43);++xbox_reuse_receipt[19];
 pitch=0;const uint32_t *shown=xbox_NvReadPresented(&pitch);OK(shown==a,44);compare(shown,pitch,false);++xbox_reuse_receipt[2];
}
int main(void){
 volatile uint32_t *r=xbox_reuse_receipt;r[0]=0x53435331;OK(xbox_NvInitPictures(),25);
 for(unsigned n=1;n<=N;++n){
  mode=0;case_n=n;for(scissorVariant=0;scissorVariant<2;++scissorVariant){
   // Never toggle the fixture-selected implementation inside a live target.
   OK(xbox_NvBegin(clear),26);++r[14];
   for(unsigned k=0;k<n;++k)draw(k,k==0,k==0||k==n-1);
   display_checks();
  }++r[1];
 }
 // A real extra->back stock-format blit invalidates all drawing state. Force
 // exactly the same previously-authored rectangle afterwards, not a changed one.
 mode=1;case_n=N+1;for(scissorVariant=0;scissorVariant<2;++scissorVariant){
   OK(xbox_NvBeginPicture(0,true,clear),28);draw(0,true,true);OK(xbox_NvEndExtra(),29);
   XboxNvBlitReceipt z=xbox_NvBlitReceipt();OK(xbox_NvBeginDisplay()&&xbox_NvCopyForFinalShow(0),30);
   XboxNvBlitReceipt t=xbox_NvBlitReceipt();EQ(t.copies,z.copies+1,31,0);EQ(t.fallbacks,z.fallbacks,32,0);
   ++r[15];draw(0,true,true);display_checks();
 }
 EQ(r[5],r[6]+r[7],34,0);EQ(r[10],r[11],35,0);EQ(r[3],r[4],36,0);EQ(r[8],34*r[7],37,0);OK(r[7]&&r[9]&&r[10],38);
 OK(xbox_NvShutdown(),39);r[17]=1;r[23]=0x50415353u;for(;;)Sleep(1000);
}
