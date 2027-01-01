// Uses a real SDK receipt, single producer and at most one unadmitted callback.
// Never infer admission from GET/PUT, PGRAPH idle, a bare VBlank or reused CRT.
#include "xbox/present_sdk_receipt.h"
#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef pb_present_ring_receipt XboxLeaseRing;

static unsigned xbox_LeaseReadyMask(const XboxLeaseRing *s){return s->ready[0] | s->ready[1]<<1 | s->ready[2]<<2;}
static bool xbox_LeaseSane(const XboxLeaseRing *s){
 if(!s || s->version!=1u || s->running!=1u || s->debug>1u || s->published>=3 || s->retired>=3 || s->back>=3)return false;
 unsigned n=0;
 for(unsigned i=0;i<3;++i){
  if(s->ready[i]>1 || (s->ready[i] && s->label[i]>=3) || !s->fb_bus[i])return false;
  for(unsigned j=0;j<i;++j)if(s->fb_bus[i]==s->fb_bus[j])return false;
  n+=s->ready[i];
 }
 if((s->retired+n)%3!=s->published)return false;
 for(unsigned j=0;j<3;++j)if(s->ready[(s->retired+j)%3]!=(j<n))return false;
 // Published live labels rotate in FIFO order even if one newer command's
 // callback has not fired yet. Duplicate/lost live framebuffer ownership is
 // never accepted for rejoining the synchronous queue.
 for(unsigned j=1;j<n;++j)if(s->label[(s->retired+j)%3]!=(s->label[(s->retired+j-1)%3]+1)%3)return false;
 // Equal cursors can mean completely empty OR completely full.
 return true;
}
static bool xbox_LeaseEmpty(const XboxLeaseRing *s){return xbox_LeaseSane(s) && !xbox_LeaseReadyMask(s) && s->published==s->retired;}
static bool xbox_LeaseAdmitted(const XboxLeaseRing *before,const XboxLeaseRing *s){
 if(!xbox_LeaseSane(before)||!xbox_LeaseSane(s)||before->ready[before->published])return false;
 for(unsigned i=0;i<3;++i)if(before->fb_bus[i]!=s->fb_bus[i])return false;
 return s->published==(before->published+1)%3 && s->back==(before->back+1)%3 &&
     s->label[before->published]==before->back;
}
static bool xbox_LeaseRetired(const XboxLeaseRing *b,const XboxLeaseRing *s){
 return b&&s&&!b->debug&&!s->debug && xbox_LeaseEmpty(b) && b->scanout_bus!=b->fb_bus[b->back] &&
     xbox_LeaseAdmitted(b,s) && xbox_LeaseEmpty(s) && s->retired==(b->retired+1)%3 &&
     s->scanout_bus==b->fb_bus[b->back];
}

static bool xbox_LeaseStock(const XboxLeaseRing *r){
 if(!xbox_LeaseSane(r) || !r->fb_bus[0] || (r->fb_bus[0]&0x3fffu) ||
    r->fb_bus[0]>0x03ffb000u-(3u*640u*480u*4u-1u))return false;
 return r->fb_bus[1]==r->fb_bus[0]+640u*480u*4u && r->fb_bus[2]==r->fb_bus[1]+640u*480u*4u;
}
static bool xbox_LeaseIsForeign(const XboxLeaseRing *r){
 return r->scanout_bus!=r->fb_bus[0]&&r->scanout_bus!=r->fb_bus[1]&&r->scanout_bus!=r->fb_bus[2];
}
static bool xbox_LeaseSafeBack(const XboxLeaseRing *r){
 if(!xbox_LeaseStock(r)||r->ready[r->published]||r->scanout_bus==r->fb_bus[r->back])return false;
 if(xbox_LeaseReadyMask(r) && (r->label[(r->published+2)%3]+1)%3!=r->back)return false;
 for(unsigned i=0;i<3;++i)if(r->ready[i]&&r->label[i]==r->back)return false;
 return true;
}

// Both actual native allocations are contiguous for the whole 640x480 image;
// no pointer witness is accepted just because the first addresses differ.
static bool xbox_LeaseSource(const XboxLeaseRing *s,uint32_t src,uint32_t dst){
 const uint32_t span=640u*480u*4u;
 return xbox_LeaseStock(s)&&dst==s->fb_bus[s->back]&&src&&!(src&63u)&&
  src<=0x03ffb000u-(span-1u)&&(src+span<=s->fb_bus[0]||src>=s->fb_bus[2]+span);
}
