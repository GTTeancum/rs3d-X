// Included only by nv2a_draw.c, one HAL renderer/pbkit producer. No allocations,
// no new GPU methods, no substitute GPU fence. Exact failure after issuance
// cannot turn into ownership of an unretired resource.
#include <windows.h>
#include <stdlib.h>
#include "xbox/present_lease.h"
#include "xbox/present_lease_api.h"
static struct {
 bool track,have_last,cpu,display,scoped,was_forced,handoff_check;
 XboxLeaseRing last;
 XboxFinalLeaseStats stats;
} lease;
static void li(uint32_t *p){if(*p!=UINT32_MAX)++*p;}
static bool lsample(XboxLeaseRing *r){return pb_get_present_ring_receipt(r)&&xbox_LeaseStock(r);}
static void linit(unsigned extras){
 memset(&lease,0,sizeof lease);
 XboxLeaseRing r;
 lease.track=extras==2 && pb_back_buffer_width()==640 && pb_back_buffer_height()==480 &&
  pb_back_buffer_pitch()==2560 && lsample(&r)&&!r.debug&&xbox_LeaseEmpty(&r)&&r.published==0&&r.retired==0&&
  r.back==1 && r.scanout_bus==r.fb_bus[0];
}
static void finish_gpu(void);
void xbox_NvLeaseBarrier(unsigned reason){
 if(!lease.cpu)return;
 if(reason>=XBOX_LEASE_REASONS)reason=XBOX_LEASE_OTHER;
 li(&lease.stats.reasons[reason]);
 finish_gpu();
}
void xbox_NvLeaseEnterFrame(void){
 if(lease.scoped)abort(); // producer ownership is neither reentrant nor multithreaded
 lease.scoped=true;
}
void xbox_NvLeaseLeaveFrame(void){
 if(!lease.scoped)abort();
 if(lease.cpu)li(&lease.stats.scopeEnds);
 xbox_NvLeaseBarrier(XBOX_LEASE_FRAME_END);lease.scoped=false;
}
static void lreceipt_after_raw_fence(void){
 if(!lease.cpu)return;
 XboxLeaseRing r;
 for(;;){
  if(!lsample(&r))abort(); // failed device/IRQL after real issue; never recycle on uncertainty
  if(xbox_LeaseAdmitted(&lease.last,&r))break;
  li(&lease.stats.blocked);Sleep(1); // never imply a completion on timeout
 }
 li(&lease.stats.admitted);li(&lease.stats.drains);lease.cpu=false;
 if(r.debug||xbox_LeaseIsForeign(&r)){lease.track=false;lease.was_forced=true;}
}
static void lguard_display_destination(void){
 if(!lease.display)return;
 // Previous drawable is a separate display ticket, even after its vertex
 // data was synchronized; do not overwrite a ready or scanned physical back.
 for(;;){
  XboxLeaseRing r;if(!lsample(&r))abort();
  const bool ack=xbox_LeaseAdmitted(&lease.last,&r);
  if(r.debug||xbox_LeaseIsForeign(&r)){lease.track=false;lease.was_forced=true;}
  if(ack && !lease.was_forced && xbox_LeaseRetired(&lease.last,&r)&&xbox_LeaseSafeBack(&r)){
   lease.display=false;li(&lease.stats.retired);return;
  }
  if(ack && lease.was_forced && xbox_LeaseSafeBack(&r)){
   // Actual SDK queue takes back ownership of an admitted old slot. This is
   // NOT a physical retirement; rejoin only the original synchronous path.
   lease.display=false;lease.handoff_check=true;li(&lease.stats.handoffs);return;
  }
  li(&lease.stats.blocked);pb_wait_for_vbl();
 }
}
static void lcheck_stock_enqueue(void){
 for(;;){XboxLeaseRing r;if(!lsample(&r))abort();
  if(xbox_LeaseAdmitted(&lease.last,&r)&&xbox_LeaseSafeBack(&r)){lease.handoff_check=false;return;}
  li(&lease.stats.blocked);pb_wait_for_vbl();
 }
}
static bool lqualify(bool authored,XboxLeaseRing *r){
 if(!lease.track || !lsample(r))return false;
 if(r->debug||xbox_LeaseIsForeign(r)){lease.track=false;return false;}
 if(!authored||!lease.scoped||!lease.have_last||lease.cpu||lease.display||vertex_used!=6)return false;
 return xbox_LeaseRetired(&lease.last,r)&&xbox_LeaseEmpty(r)&&xbox_LeaseSafeBack(r);
}
static void llatch(bool fast,const XboxLeaseRing *before,bool sampled){
 if(!lease.track){if(fast)abort();return;}
 if(!sampled || before->ready[before->published] || (lease.have_last&&!xbox_LeaseAdmitted(&lease.last,before))){
  if(fast)abort();lease.track=false;return;
 }
 lease.last=*before;lease.have_last=true;
 if(!fast)return;
 lease.cpu=lease.display=true;li(&lease.stats.fast);
 XboxLeaseRing now;if(!lsample(&now))abort();
 if(!xbox_LeaseAdmitted(before,&now))li(&lease.stats.early); // actual not-yet-admitted after return from SDK
 if(now.debug||xbox_LeaseIsForeign(&now)){lease.track=false;lease.was_forced=true;}
}
XboxFinalLeaseStats xbox_NvLeaseStats(void){
 XboxFinalLeaseStats r=lease.stats;r.active=lease.track;r.pending=lease.cpu;
 r.display=lease.display;r.arena=vertex_used;r.scoped=lease.scoped;return r;
}
