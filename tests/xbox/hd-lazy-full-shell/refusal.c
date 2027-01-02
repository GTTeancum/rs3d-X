// Donor-free fault arms exercise the actual production modern_device.c.
// Arms never subvert the original fatal outcome: a test-only replacement
// for abort records the reason, verifies no later transaction, then cleans
// up *after observing* the refusal and sleeps for the external test runner.
#include <windows.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"
#include "xbox/hd720_device.h"
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_slots.h"

enum{MGC,VER,KIND,ENC,STOCK,INIT,CREATE,OWNED_BYTES,PRE,POST,UNRESERVED,HELD,UPDATE,DRAW,CLOSE,INJECT,LOG_REASON,FATAL_BRANCH,RETAINED,NOFREE,SAME_ISS,SAME_RET,SAME_CRT,CLEAN_FREE,EMPTY,DEBUG_RESTORED,STOP,STAGE,WORDS};
volatile uint32_t xbox_hd_lazy_fault[WORDS],xbox_hd_lazy_fault_detail[8];
#define R xbox_hd_lazy_fault
static XboxNvTexture *descriptor;
static void *original_pixels,*reservations[80];
static unsigned blocks,dirty,cleaning,free_events,sample;
static uint32_t orig_debug;
static XboxHdPresentStats before;
static void fail(unsigned code,unsigned a,unsigned want){
 volatile uint32_t *f=xbox_hd_lazy_fault_detail;
 f[0]=code;f[1]=sample;f[2]=dirty;f[3]=cleaning;f[4]=blocks;f[5]=a;f[6]=want;f[7]=VIDEOREG(0x00600800u)&0x03ffffffu;
 R[STAGE]=0x4641494c;for(;;)Sleep(1000);
}
#define NEED(v,n) do{if(!(v))fail(n,0,1);}while(0)
static unsigned pages(void){MM_STATISTICS m={.Length=sizeof m};NEED(NT_SUCCESS(MmQueryStatistics(&m))&&m.TotalPhysicalPages==16384,1);return m.AvailablePages;}
/* Test memory is ordinary private virtual allocation in bounded blocks. Never
 * reserve away system slots or video surfaces. Stop with substantial space
 * left for original refusal diagnostics, but fewer than 300 physical pages. */
static void reserve_pressure(void){
 for(unsigned attempts=0;attempts<80;++attempts){
  unsigned n=pages();if(n<=250){NEED(n>=80&&blocks>0,2);return;}
  unsigned k=n>448?256:n-192;void *mem=NULL;
  while(k>=4&&!mem){mem=VirtualAlloc(NULL,(size_t)k*4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(!mem)k/=2;}
  NEED(mem&&blocks<sizeof reservations/sizeof reservations[0],3);reservations[blocks++]=mem;
  volatile uint8_t *bytes=(volatile uint8_t*)mem;for(unsigned i=0;i<k;++i)bytes[i*4096]=(uint8_t)i;
 }fail(4,blocks,0);
}
static void release_pressure(void){while(blocks){void *p=reservations[--blocks];NEED(VirtualFree(p,0,MEM_RELEASE),5);reservations[blocks]=NULL;}}
bool proof_shell_create(XboxNvTexture*t,uint32_t w,uint32_t h,const uint8_t*p,uint32_t pitch){
 NEED(dirty&&t&&!t->memory&&w==640&&h==480&&!p&&!pitch&&!R[CREATE],6);descriptor=t;++R[CREATE];
 if(R[KIND]==1)reserve_pressure();
 R[HELD]=blocks;R[PRE]=pages();bool ok=xbox_NvTextureCreate(t,w,h,p,pitch);R[POST]=pages();
 if(R[KIND]==1){
  NEED(R[PRE]<300&&R[PRE]>=80&&!ok&&!t->memory&&!R[OWNED_BYTES]&&blocks,7);
  release_pressure();R[UNRESERVED]=pages();NEED(R[UNRESERVED]>R[PRE]+300,8);
 }else{
  NEED(ok&&t->memory&&!blocks,9);original_pixels=t->memory;R[OWNED_BYTES]=MmQueryAllocationSize(original_pixels);
  NEED(R[OWNED_BYTES]==1228800&&R[PRE]>=R[POST]&&R[PRE]-R[POST]==300&&t->width==640&&t->height==480&&t->pitch==2560&&!t->swizzled,10);
 }
 return ok;
}
bool proof_shell_update(XboxNvTexture*t,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t*p,uint32_t pitch){
 NEED(R[KIND]>=2&&dirty&&t==descriptor&&t->memory==original_pixels&&!R[UPDATE]&&!x&&!y&&w==640&&h==480&&pitch==2560,11);
 ++R[UPDATE];return xbox_NvTextureUpdate(t,x,y,w,h,p,pitch);
}
bool proof_shell_begin(unsigned id,bool clear,uint32_t arg){return xbox_NvBeginPicture(id,clear,arg);}
bool proof_shell_draw(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
 NEED(R[KIND]>=2&&dirty&&t==descriptor&&t->memory==original_pixels&&R[UPDATE]==1&&!R[DRAW],12);
 ++R[DRAW];return xbox_NvDrawTL(v,n,s,t);
}
bool proof_shell_end(void){
 bool closed=xbox_NvEndExtra();if(!dirty)return closed;
 NEED(R[KIND]>=2&&R[DRAW]==1&&closed&&!R[CLOSE]&&!R[INJECT],13);++R[CLOSE];
 if(R[KIND]==3)return true;
 // The real GPU drain/close completed, but device receives a refusal. This is
 // an injected negative ownership control, NOT a claim of an actual GPU fault.
 ++R[INJECT];return false;
}
bool proof_shell_show(unsigned pic){
 if(dirty&&R[KIND]==3){NEED(R[CLOSE]==1&&R[DRAW]==1&&!R[INJECT]&&pic<2,30);++R[INJECT];return false;}
 return xbox_NvHdShow(pic);
}
void proof_shell_destroy(XboxNvTexture*t){
 NEED(cleaning&&t==descriptor,14);
 if(t->memory){NEED(R[KIND]>=2&&t->memory==original_pixels&&!free_events,15);++free_events;}
 xbox_NvTextureDestroy(t);NEED(!t->memory,16);
}
void proof_device_log(const char *fmt,...){
 if(strcmp(fmt,"Xbox native device stopped: %s\n"))return;
 va_list a;va_start(a,fmt);const char *where=va_arg(a,const char*);va_end(a);
 if(R[KIND]==1&&!strcmp(where,"native full shell overlay allocation"))R[LOG_REASON]=1;
 else if(R[KIND]==2&&!strcmp(where,"native shell dirty overlay"))R[LOG_REASON]=2;
 else if(R[KIND]==3&&!strcmp(where,"native shell show"))R[LOG_REASON]=3;
 else fail(17,R[KIND],0);
}
_Noreturn void proof_device_abort(void){
 NEED(dirty&&!cleaning&&!blocks&&R[LOG_REASON]==R[KIND]&&!R[FATAL_BRANCH]&&descriptor,18);++R[FATAL_BRANCH];
 R[RETAINED]=descriptor->memory!=NULL;R[NOFREE]=!free_events;
 if(R[KIND]==1)NEED(!R[RETAINED]&&!R[UPDATE]&&!R[DRAW]&&!R[CLOSE]&&!R[INJECT],19);
 else NEED(R[RETAINED]&&descriptor->memory==original_pixels&&R[UPDATE]==1&&R[DRAW]==1&&R[CLOSE]==1&&R[INJECT]==1,20);
 XboxHdPresentStats now=xbox_NvHdStats();
 R[SAME_ISS]=now.issued==before.issued;R[SAME_RET]=now.retired==before.retired;
 R[SAME_CRT]=(VIDEOREG(0x00600800u)&0x03ffffffu)==before.last_bus&&now.last_bus==before.last_bus;
 NEED(R[SAME_ISS]&&R[SAME_RET]&&R[SAME_CRT]&&R[NOFREE]&&before.retired>0,21);
 cleaning=1;dirty=0;modern_Shutdown();
 pb_present_ring_receipt s;NEED(pb_get_present_ring_receipt(&s)&&!s.running,22);
 R[CLEAN_FREE]=free_events;R[EMPTY]=!descriptor->memory;
 R[DEBUG_RESTORED]=(VIDEOREG(0x00600800u)&0x03ffffffu)==orig_debug;
 NEED(R[CLEAN_FREE]==(R[KIND]>=2)&&R[EMPTY]&&R[DEBUG_RESTORED],23);
 R[STOP]=1;R[STAGE]=0x50415353;for(;;)Sleep(1000);
}
int main(void){
 R[MGC]=0x4c464552;R[VER]=1;R[KIND]=RS3D_TEST_LAZY_REFUSAL;R[ENC]=XVideoGetEncoderSettings();
 R[STAGE]=0x4c495645;NEED((R[KIND]>=1&&R[KIND]<=3)&&(R[ENC]&VIDEO_MODE_720P),24);(void)pages();R[STOCK]=16384;
 xbox_HdSetDomain(false);NEED(modern_Init(640,480,32,0,0,1,0)&&xbox_NvHdQuiesce(),25);R[INIT]=1;
 XboxHdLayout l;NEED(pb_hd_layout(&l)&&l.w==1280&&l.h==720&&l.color_pitch==5120&&l.color_count==3&&l.debug_allocation>=3686400,26);orig_debug=l.debug_bus;
 before=xbox_NvHdStats();NEED(before.issued==before.retired&&before.retired&&before.last_bus,27);
 HalFrameBufferInfo fb;NEED(modern_LockFrameBuffer(0,&fb)&&fb.bpp==32&&fb.pitch==2560,28);
 ((uint32_t*)fb.pixels)[173*640+39]=0x00ee3384u;dirty=1;sample=1;
 (void)modern_UnlockFrameBuffer();fail(29,R[KIND],0);return 0;
}
