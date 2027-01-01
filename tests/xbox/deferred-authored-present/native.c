// Native synthetic images only. No original game/media. This is the compiled-in
// real display lease, not a simulator. Monotonic actual counters aren't replaced
// by expectations: a lack of observed asynchronous admission explicitly fails.
#include <windows.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/nv2a_draw.h"
#include "xbox/present_lease_api.h"
#include "xbox/present_lease.h"
enum { W=640,H=480,AREA=W*H,GOOD=6 };
volatile uint32_t xbox_async_receipt[24],xbox_async_failure[8];
static XboxNvTexture tex;
static const uint8_t rgba[16]={1,2,3,255,4,5,6,255,7,8,9,255,10,11,12,255};
static void bad(unsigned why,unsigned a,unsigned b){
 xbox_async_failure[0]=why;xbox_async_failure[1]=a;xbox_async_failure[2]=b;
 xbox_async_receipt[22]=why;xbox_async_receipt[23]=0x4641494cu;for(;;)Sleep(1000);
}
#define OK(x,n) do{if(!(x))bad((n),0,0);}while(0)
static XboxLeaseRing snap(void){XboxLeaseRing s;OK(pb_get_present_ring_receipt(&s)&&xbox_LeaseStock(&s),1);return s;}
static uint32_t col(unsigned g){return 0xff000000u|(g*0x192b37u&0xffffffu);}
static void paint(unsigned p,unsigned g){OK(xbox_NvBeginPicture(p,true,col(g))&&xbox_NvEndExtra(),2);}
static void check(const uint32_t *p,uint32_t pitch,uint32_t want,unsigned index){
 OK(p&&pitch==W*4,3);const volatile uint32_t *v=(const volatile uint32_t*)p;
 for(unsigned i=0;i<AREA;++i)if(v[i]!=want){xbox_async_failure[3]=i;bad(4,v[i],want);}
 xbox_async_receipt[index]+=AREA;
}
static void view(const XboxLeaseRing *b,bool require_retired){
 uint32_t start=GetTickCount();
 for(;;){XboxLeaseRing s=snap();
  bool yes=require_retired?xbox_LeaseRetired(b,&s):xbox_LeaseAdmitted(b,&s);
  if(yes)return;if((uint32_t)(GetTickCount()-start)>5000u)bad(5,s.published,s.retired);Sleep(1);
 }
}
static XboxLeaseRing prime(unsigned picture,unsigned gen){
 paint(picture,gen);XboxLeaseRing b=snap();OK(xbox_LeaseEmpty(&b),6);
 OK(xbox_NvBeginDisplay()&&xbox_NvCopyPictureToBack(picture)&&xbox_NvPresent(),7);
 view(&b,true);return b;
}
static void submit_early(unsigned picture,unsigned gen,XboxLeaseRing *b){
 paint(picture,gen);*b=snap();OK(xbox_LeaseEmpty(b),8);
 XboxFinalLeaseStats d=xbox_NvLeaseStats();xbox_NvLeaseEnterFrame();
 OK(xbox_NvShowOwnedFinal(picture),9);XboxFinalLeaseStats q=xbox_NvLeaseStats();
 OK(q.fast==d.fast+1&&q.drains==d.drains&&q.pending&&q.display&&q.scoped&&q.arena==6,10);
 ++xbox_async_receipt[1]; // physically submitted original six-vertex quad, no CPU wait/reset
 uint32_t p=0;OK(!xbox_NvReadPicture(2,&p)&&!xbox_NvEndExtra(),11);
 q=xbox_NvLeaseStats();OK(q.pending&&q.arena==6,12);++xbox_async_receipt[2];
}
static void first_dependency(unsigned k,unsigned pic,unsigned gen){
 XboxFinalLeaseStats d=xbox_NvLeaseStats();uint32_t pitch=0;const uint32_t *a=NULL;
 unsigned reason=XBOX_LEASE_OTHER;
 switch(k){
 case 0:reason=XBOX_LEASE_READ;a=xbox_NvReadPresented(&pitch);check(a,pitch,col(gen),7);break;
 case 1:reason=XBOX_LEASE_READ;a=xbox_NvReadPicture(pic,&pitch);check(a,pitch,col(gen),8);break;
 case 2:reason=XBOX_LEASE_BEGIN;paint(pic^1,gen+20);break;
 case 3:reason=XBOX_LEASE_TEXTURE;OK(xbox_NvTextureCreate(&tex,2,2,NULL,0),13);OK(xbox_NvLeaseStats().pending,14);
        OK(xbox_NvTextureUpdate(&tex,0,0,2,2,rgba,8),15);break;
 case 4:reason=XBOX_LEASE_TEXTURE;xbox_NvTextureDestroy(&tex);OK(!tex.memory,16);break;
 case 5:reason=XBOX_LEASE_FRAME_END;xbox_NvLeaseLeaveFrame();break;
 }
 XboxFinalLeaseStats q=xbox_NvLeaseStats();
 OK(!q.pending&&q.drains==d.drains+1&&q.admitted==d.admitted+1&&q.reasons[reason]==d.reasons[reason]+1,17);
 if(q.scoped)xbox_NvLeaseLeaveFrame();++xbox_async_receipt[3];
}
int main(void){
 volatile uint32_t *r=xbox_async_receipt;r[0]=0x4c534531u;
 OK(xbox_NvInitPictures(),20);prime(0,11);
 // Direct/unscoped final helper must remain synchronous, even with a qualified ring.
 paint(0,12);XboxLeaseRing b=snap();OK(xbox_NvShowOwnedFinal(0),21);XboxFinalLeaseStats z=xbox_NvLeaseStats();
 OK(!z.pending&&!z.display&&!z.fast&&z.sync==1,22);view(&b,true);++r[4];
 for(unsigned k=0;k<GOOD;++k){unsigned pic=k&1,gen=13+k;submit_early(pic,gen,&b);first_dependency(k,pic,gen);view(&b,true);
  uint32_t pitch=0;const uint32_t *p=xbox_NvReadPresented(&pitch);check(p,pitch,col(gen),9);
  OK((uint32_t)MmGetPhysicalAddress((void*)p)==b.fb_bus[b.back],23);++r[5];
 }
 // An actual asynchronous show, then an explicit supported SDK debug takeover:
 // penultimate slot must still await physical selection even after true callback.
 submit_early(0,30,&b);pb_show_debug_screen();uint32_t pitch=0;
 const uint32_t *p=xbox_NvReadPresented(&pitch);check(p,pitch,col(30),10);XboxLeaseRing held=snap();
 OK(held.debug && xbox_LeaseIsForeign(&held) && xbox_LeaseAdmitted(&b,&held) &&
    held.ready[b.published] && !xbox_LeaseRetired(&b,&held),24);++r[6];
 xbox_NvLeaseLeaveFrame();XboxFinalLeaseStats before=xbox_NvLeaseStats();
 OK(!before.pending&&before.display&&!before.active,25);
 // Render exact original pictures even while debug owns scanout. One explicit
 // checked transfer to stock; subsequent performs the ordinary cached-free retry protocol.
 for(unsigned j=0;j<2;++j){unsigned pic=j&1,gen=31+j;paint(pic,gen);XboxLeaseRing sb=snap();
  OK(xbox_LeaseSafeBack(&sb),26);xbox_NvLeaseEnterFrame();OK(xbox_NvShowOwnedFinal(pic),27);
  XboxFinalLeaseStats q=xbox_NvLeaseStats();OK(!q.active&&!q.pending&&!q.display&&q.fast==before.fast,28);
  xbox_NvLeaseLeaveFrame();view(&sb,false);pitch=0;p=xbox_NvReadPresented(&pitch);check(p,pitch,col(gen),11);++r[12];
 }
 XboxLeaseRing full=snap();OK(full.debug&&xbox_LeaseReadyMask(&full)==7&&full.published==full.retired&&
      !xbox_LeaseEmpty(&full)&&!xbox_LeaseSafeBack(&full)&&pb_finished()==1,29);
 XboxLeaseRing reject=snap();OK(reject.back==full.back&&reject.published==full.published&&xbox_LeaseReadyMask(&reject)==7,30);++r[13];
 // Foreign/debug fail-closed did not falsely count retirement or lose a stock slot.
 XboxFinalLeaseStats end=xbox_NvLeaseStats();
 OK(end.handoffs==1&&end.retired==GOOD&&end.fast==GOOD+1&&end.drains==end.fast&&end.admitted==end.fast,31);
 OK(end.scopeEnds==1,32);r[14]=end.retired;r[15]=end.handoffs;r[16]=end.drains;r[17]=end.admitted;r[18]=end.scopeEnds;
 OK(end.early>0,33);r[19]=end.early; // exact real count, intentionally variable
 pb_show_front_screen();uint32_t start=GetTickCount();for(;;){XboxLeaseRing s=snap();
  if(xbox_LeaseEmpty(&s)&&s.published==full.published&&s.scanout_bus==s.fb_bus[(full.back+2)%3])break;
  if((uint32_t)(GetTickCount()-start)>5000)bad(34,s.retired,s.published);Sleep(1);}
 pitch=0;p=xbox_NvReadPresented(&pitch);check(p,pitch,col(32),20);
 OK(xbox_NvShutdown(),35);r[21]=1;r[23]=0x50415353u;for(;;)Sleep(1000);
}
