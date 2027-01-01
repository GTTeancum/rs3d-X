// Deterministic 384-packet workload. Exact framebuffer and command audits stay outside timing.
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <string.h>
#include <stdint.h>
#include "xbox/nv2a_draw.h"
extern void fixtureSelect(unsigned candidate,unsigned audit);
enum {W=640,H=480,P=W*H,N=384,SAMPLES=16};
static const uint32_t bg=0xff0b1329;
typedef struct Job{XboxNvState s;D3DTLVERTEX v[6];}Job;
static Job jobs[N],original[N];static uint32_t gold[P],old[N][32];static uint8_t words[N];
static unsigned phase,arm,k,seen,sample;
volatile uint32_t xbox_scissor_ab_receipt[32],xbox_scissor_ab_failure[8],xbox_scissor_ab_times[SAMPLES][12];
static const unsigned order[SAMPLES]={0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1};
static void bad(unsigned line,unsigned at,uint32_t got,uint32_t want){
 volatile uint32_t*f=xbox_scissor_ab_failure;f[0]=line;f[1]=phase;f[2]=arm;f[3]=k;f[4]=sample;f[5]=at;f[6]=got;f[7]=want;
 xbox_scissor_ab_receipt[31]=0x4641494c;for(;;)Sleep(1000);
}
#define EQ(x,y,line,at) do{uint32_t a=(uint32_t)(x),b=(uint32_t)(y);if(a!=b)bad(line,at,a,b);}while(0)
#define OK(x,line) EQ(!!(x),1,line,0)
static void make_jobs(void){
 unsigned s=0;
 for(unsigned i=0;i<N;++i){if(i&&(i&15)<9)++s;
  Job*j=&jobs[i];unsigned cell=i%96;float x0=10+52*(cell%12),y0=12+56*(cell/12),x1=x0+39,y1=y0+38;
  j->s=(XboxNvState){.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.depth=(s&8)?XBOX_NV_DEPTH_LEQUAL:XBOX_NV_DEPTH_OFF,
   .depth_write=(s&16)!=0,.blend=(s&1)?XBOX_NV_BLEND_ALPHA:XBOX_NV_BLEND_OFF,.cull=XBOX_NV_CULL_OFF,
   .rgba_write_mask=(s&4)?7:15,.alpha_test=(s&2)!=0,.scissor={0,0,W,H}};
  if((i/128)&1){j->s.scissor[0]=73;j->s.scissor[1]=48;j->s.scissor[2]=501;j->s.scissor[3]=361;}
  unsigned layer=i/96;uint32_t c=((108u+i%132)<<24)|((38+(i*13)%196)<<16)|((44+(i*7)%186)<<8)|(47+(i*11)%181);
  float x[6]={x0,x1,x0,x1,x1,x0},y[6]={y0,y0,y1,y0,y1,y1};
  for(unsigned v=0;v<6;++v)j->v[v]=(D3DTLVERTEX){x[v],y[v],.62f-.095f*layer,1,c,0,0,0};
 }
 memcpy(original,jobs,sizeof jobs);
}
static uint32_t head(unsigned method){return 0x00040000u|method;}
void fixtureAudit(const uint32_t *s,const uint32_t *e){
 volatile uint32_t*r=xbox_scissor_ab_receipt;OK(phase==0&&k<N,1);EQ(seen,0,2,k);++seen;
 unsigned setter=k%16<9;OK(setter,3);bool win=!arm||k%128==0;unsigned n=(unsigned)(e-s),last=win?34:0;
 OK(n>=last&&n-last<=32&&(n&1)==0,4);unsigned nw=n-last;
 if(!arm){words[k]=(uint8_t)nw;memcpy(old[k],s,nw*4);}else{EQ(nw,words[k],5,k);for(unsigned i=0;i<nw;++i)EQ(s[i],old[k][i],6,i);}
 for(unsigned i=0;i<nw;i+=2){unsigned m=s[i]&0x1fffu;OK(m!=NV097_SET_WINDOW_CLIP_TYPE&&!(m>=NV097_SET_WINDOW_CLIP_HORIZONTAL&&m<NV097_SET_WINDOW_CLIP_HORIZONTAL+32)&&!(m>=NV097_SET_WINDOW_CLIP_VERTICAL&&m<NV097_SET_WINDOW_CLIP_VERTICAL+32),7);}
 if(win){const uint16_t *sc=jobs[k].s.scissor;const uint32_t *w=s+nw;
  EQ(w[0],head(NV097_SET_WINDOW_CLIP_TYPE),8,k);EQ(w[1],0,9,k);
  for(unsigned i=0;i<8;++i){EQ(w[2+i*4],head(NV097_SET_WINDOW_CLIP_HORIZONTAL+4*i),10,i);EQ(w[3+i*4],((sc[0]+sc[2]-1)<<16)|sc[0],11,i);
   EQ(w[4+i*4],head(NV097_SET_WINDOW_CLIP_VERTICAL+4*i),12,i);EQ(w[5+i*4],((sc[1]+sc[3]-1)<<16)|sc[1],13,i);}
 }else ++r[5];++r[1+arm];r[6+arm]+=nw;r[8+arm]+=last;
}
static void audit_draws(void){
 volatile uint32_t*r=xbox_scissor_ab_receipt;
 for(k=0;k<N;++k){seen=0;const Job*j=&jobs[k];if(k==0||k==N-1){XboxNvState bads=j->s;bads.scissor[2]=0;OK(!xbox_NvDrawTL(j->v,6,&bads,NULL),14);EQ(seen,0,15,k);++r[15];}
  OK(xbox_NvDrawTL(j->v,6,&j->s,NULL),16);EQ(seen,k%16<9,17,k);if(!seen)++r[3+arm];
 }
}
static __attribute__((noinline)) bool raw_draws(void){
 // No per-draw timer, marker, failure logging, counters, or branches on the arm.
 for(unsigned i=0;i<N;++i){const Job*j=&jobs[i];if(!xbox_NvDrawTL(j->v,6,&j->s,NULL))return false;}return true;
}
static void keep64(volatile uint32_t *p,uint64_t v){p[0]=(uint32_t)v;p[1]=(uint32_t)(v>>32);}
static void verify_pixels(const uint32_t *buf,unsigned pitch,bool save,unsigned which){
 volatile uint32_t*r=xbox_scissor_ab_receipt;OK(buf&&pitch==W*4,18);const volatile uint32_t*p=buf;
 EQ(p[0],bg,19,0);EQ(p[P-1],bg,20,P-1);unsigned painted=0,variations=0;uint32_t first=0;
 for(unsigned cell=0;cell<96;++cell){unsigned x=10+52*(cell%12),y=12+56*(cell/12),at=(y+13)*W+x+12;uint32_t v=p[at];if(v!=bg)++painted;if(!cell)first=v;else variations+=v!=first;EQ(p[at-14],bg,21,at-14);}
 OK(painted>=80&&variations>=50,22);
 for(unsigned i=0;i<P;++i){uint32_t v=p[i];if(save)gold[i]=v;else EQ(v,gold[i],23,i);}
 r[11+which]+=P;
}
static void present_checked(void){
 volatile uint32_t*r=xbox_scissor_ab_receipt;unsigned pitch=0;const uint32_t*p=xbox_NvReadPicture(0,&pitch);
 verify_pixels(p,pitch,phase==0&&!arm,0);
 // No audit markers or timer samples in this common observation pass.
 fixtureSelect(0,0);OK(xbox_NvBeginDisplay()&&xbox_NvCopyPictureToBack(0),24);
 const uint32_t*back=xbox_NvReadBack(&pitch);verify_pixels(back,pitch,false,1);
 unsigned bus=(uint32_t)MmGetPhysicalAddress((void*)back),start=pb_get_vbl_counter();OK(xbox_NvPresent(),25);
 bool yes=false;for(unsigned i=0;i<48;++i){unsigned a=pb_get_vbl_counter(),crt=VIDEOREG(0x00600800u)&0x03ffffffu,b=pb_get_vbl_counter();
  if(a==b&&a!=start&&(uint32_t)(a-start)<0x80000000u&&crt==bus){yes=true;break;}pb_wait_for_vbl();}
 OK(yes,26);p=xbox_NvReadPresented(&pitch);OK(p==back,27);verify_pixels(p,pitch,false,2);++r[10];
 OK(!memcmp(jobs,original,sizeof jobs),28);
}
static void frame(void){
 volatile uint32_t*r=xbox_scissor_ab_receipt;fixtureSelect(arm,phase==0);
 OK(xbox_NvBeginPicture(0,true,bg),29); // exact same target, clear, full prior drain for both arms
 if(phase==0){audit_draws();OK(xbox_NvEndExtra(),30);}
 else if(phase==1){OK(raw_draws()&&xbox_NvEndExtra(),31);++r[14];}
 else{
  uint32_t m0=GetTickCount();uint64_t t0=KeQueryPerformanceCounter();
  bool rendered=raw_draws();uint64_t t1=KeQueryPerformanceCounter();uint32_t m1=GetTickCount();
  bool finished=xbox_NvEndExtra();uint64_t t2=KeQueryPerformanceCounter();uint32_t m2=GetTickCount();
  OK(rendered&&finished&&t2>t0&&t1>=t0&&t2>=t1,32);
  volatile uint32_t*u=xbox_scissor_ab_times[sample];keep64(u,t1-t0);keep64(u+2,t2-t1);keep64(u+4,t2-t0);
  u[6]=m1-m0;u[7]=m2-m1;u[8]=m2-m0;u[9]=arm;u[10]=sample;u[11]=0x54494d45u;++r[16+arm];
 }
 present_checked();
}
int main(void){volatile uint32_t*r=xbox_scissor_ab_receipt;r[0]=0x53414231u;make_jobs();OK(xbox_NvInitPictures(),33);
 uint64_t freq=KeQueryPerformanceFrequency();OK(freq,34);keep64(r+18,freq);
 for(phase=0;phase<2;++phase)for(arm=0;arm<2;++arm)frame();
 phase=2;for(sample=0;sample<SAMPLES;++sample){arm=order[sample];frame();}
 OK(KeQueryPerformanceFrequency()==freq,35);OK(xbox_NvShutdown(),36);r[20]=1;
 EQ(r[1],216,37,1);EQ(r[2],216,38,2);EQ(r[3],168,39,3);EQ(r[4],168,40,4);EQ(r[5],213,41,5);
 EQ(r[6],4968,42,6);EQ(r[6],r[7],43,6);EQ(r[8],216*34,44,8);EQ(r[9],3*34,45,9);EQ(r[10],20,46,10);
 EQ(r[11],P*20,47,11);EQ(r[12],P*20,48,12);EQ(r[13],P*20,49,13);EQ(r[14],2,50,14);EQ(r[15],4,51,15);EQ(r[16],8,52,16);EQ(r[17],8,53,17);
 r[31]=0x50415353u;for(;;)Sleep(1000);
}
