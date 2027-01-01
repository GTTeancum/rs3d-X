#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "xbox/present_lease.h"
static XboxLeaseRing r;static unsigned checks,raw,pending,delay,allow_vbl,waited;
static uint32_t vertex_used;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"lease model check %u line %d\n",checks,__LINE__);exit(1);}}while(0)
bool pb_get_present_ring_receipt(pb_present_ring_receipt *p){*p=r;return true;}
static int pb_back_buffer_width(void){return 640;}static int pb_back_buffer_height(void){return 480;}static int pb_back_buffer_pitch(void){return 2560;}
static void callback(void){
 if(!pending)return;if(delay){--delay;return;}unsigned p=r.published;r.ready[p]=1;r.label[p]=(r.back+2)%3;r.published=(p+1)%3;pending=0;
}
void Sleep(uint32_t ms){(void)ms;CHECK(++waited<50);callback();}
static uint32_t pb_wait_for_vbl(void){
 CHECK(++waited<50);r.vbl++;callback();
 if(allow_vbl && !r.debug && r.ready[r.retired]){unsigned i=r.retired;r.scanout_bus=r.fb_bus[r.label[i]];r.ready[i]=0;r.retired=(i+1)%3;}
 return r.vbl;
}
#include "xbox/present_lease_runtime.inl"
static void finish_gpu(void){++raw;lreceipt_after_raw_fence();vertex_used=0;}
static void seed(void){
 memset(&r,0,sizeof r);r.version=r.running=1;r.back=1;r.fb_bus[0]=0x400000;
 for(unsigned i=1;i<3;++i)r.fb_bus[i]=r.fb_bus[i-1]+640*480*4;
 r.scanout_bus=r.fb_bus[0];raw=pending=delay=waited=0;allow_vbl=1;vertex_used=0;linit(2);CHECK(lease.track);
}
static void queue(bool fast){
 XboxLeaseRing before=r;CHECK(!pending&&!r.ready[r.published]);pending=1;r.back=(r.back+1)%3;
 llatch(fast,&before,true);
}
int main(void){
 seed();XboxLeaseRing b;vertex_used=6;CHECK(!lqualify(true,&b));xbox_NvLeaseEnterFrame();
 CHECK(!lqualify(true,&b));CHECK(xbox_LeaseSource(&r,r.fb_bus[2]+640*480*4,r.fb_bus[r.back]));
 CHECK(!xbox_LeaseSource(&r,r.fb_bus[0]-64,r.fb_bus[r.back]));CHECK(!xbox_LeaseSource(&r,r.fb_bus[1],r.fb_bus[r.back]));
 CHECK(!xbox_LeaseSource(&r,64,r.fb_bus[(r.back+1)%3]));queue(false);
 CHECK(!lqualify(true,&b));callback();CHECK(!lqualify(true,&b));pb_wait_for_vbl();CHECK(lqualify(true,&b));
 for(unsigned g=0;g<48;++g){
  vertex_used=6;CHECK(lqualify(true,&b));delay=g%4;waited=0;queue(true);
  CHECK(lease.cpu&&lease.display&&vertex_used==6&&lease.stats.early==g+1);raw=0;
  xbox_NvLeaseBarrier(g%XBOX_LEASE_REASONS);CHECK(raw==1&&!lease.cpu&&lease.display&&vertex_used==0);
  CHECK(!pending&&lease.stats.admitted==g+1&&lease.stats.drains==g+1);
  lguard_display_destination();CHECK(!lease.display&&!lease.handoff_check&&lease.stats.retired==g+1);
 }
 // Previously admitted-but-not-selected, then debug takeover: must not invent retirement.
 vertex_used=6;CHECK(lqualify(true,&b));delay=2;waited=0;queue(true);r.debug=1;r.scanout_bus=0x3f0b000;
 xbox_NvLeaseBarrier(XBOX_LEASE_READ);CHECK(!pending&&!lease.cpu&&!lease.track&&lease.was_forced);
 lguard_display_destination();CHECK(!lease.display&&lease.handoff_check&&lease.stats.handoffs==1&&lease.stats.retired==48);
 lcheck_stock_enqueue();CHECK(!lease.handoff_check&&xbox_LeaseSafeBack(&r));xbox_NvLeaseLeaveFrame();
 // Invalid/full/scanned/duplicate slot/source must never qualify.
 seed();r.ready[0]=r.ready[1]=r.ready[2]=1;r.label[0]=1;r.label[1]=2;r.label[2]=0;CHECK(xbox_LeaseStock(&r)&&!xbox_LeaseSafeBack(&r));
 r.ready[0]=r.ready[1]=r.ready[2]=0;r.scanout_bus=r.fb_bus[r.back];CHECK(!xbox_LeaseSafeBack(&r));
 r.scanout_bus=0x3f0b000;r.ready[0]=1;r.label[0]=r.back;r.published=1;CHECK(!xbox_LeaseSafeBack(&r));r.fb_bus[1]=r.fb_bus[0];CHECK(!xbox_LeaseStock(&r));
 printf("PASS %u conservative runtime/ticket checks, ring wraps through 48 live leases, delayed callbacks, all barriers, debug/foreign, full/active slot and overlapping source refusals.\n",checks);return 0;
}
