// Native 720p only. Three SDK scanout-capable colors; two original logical
// pictures. No shadow 720p color and no GPU write permission from time alone.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "xbox/present_sdk_receipt.h"
#define XHD_W 1280u
#define XHD_H 720u
#define XHD_PITCH 5120u
#define XHD_BYTES (XHD_PITCH*XHD_H)
#define XHD_NONE 3u
#define XHD_LIMIT 0x03ffb000u
_Static_assert(XHD_BYTES==3686400u&&XHD_BYTES%16384u==0,"HD tile memory");
typedef struct {unsigned logical,oldslot,dst,copy,whole;uint64_t generation;} XboxHdWrite;
typedef struct {unsigned pic[2],valid[2],initialized,writing;uint64_t generation;XboxHdWrite claim;uint32_t bus[3];unsigned pend_slot,published,retired,scan;uint32_t vbl;} XboxHdSlots;
enum { XHD_BAD=-1,XHD_WAIT=0,XHD_GO=1 };
static inline unsigned xbox_HdScan(const pb_present_ring_receipt *r){for(unsigned i=0;i<3;++i)if(r->scanout_bus==r->fb_bus[i])return i;return XHD_NONE;}
static inline bool xbox_HdShape(const pb_present_ring_receipt *r){
    if(!r||r->version!=PB_PRESENT_RING_RECEIPT_VERSION||r->running!=1||r->debug>1||r->back>=3||r->published>=3||r->retired>=3)return false;
    if(!r->fb_bus[0]||(r->fb_bus[0]&0x3fffu)||r->fb_bus[0]>XHD_LIMIT-(3*XHD_BYTES-1u)||r->fb_bus[1]!=r->fb_bus[0]+XHD_BYTES||r->fb_bus[2]!=r->fb_bus[1]+XHD_BYTES)return false;
    unsigned n=0;for(unsigned i=0;i<3;++i){if(r->ready[i]>1||(r->ready[i]&&r->label[i]>=3))return false;n+=r->ready[i];}
    if((r->retired+n)%3!=r->published)return false;
    for(unsigned i=0;i<3;++i)if(r->ready[(r->retired+i)%3]!=(i<n))return false;
    return true;
}
static inline bool xbox_HdEmpty(const pb_present_ring_receipt *r){return !r->ready[0]&&!r->ready[1]&&!r->ready[2]&&r->retired==r->published;}
static inline bool xbox_HdInit(XboxHdSlots *s,const pb_present_ring_receipt *r){
    if(!s||!xbox_HdShape(r)||r->debug||!xbox_HdEmpty(r))return false;
    const unsigned scan=xbox_HdScan(r);if(scan>=3)return false;
    *s=(XboxHdSlots){.pic={(scan+1)%3,(scan+2)%3},.initialized=1,.pend_slot=XHD_NONE,.generation=1,.published=r->published,.retired=r->retired,.scan=scan};
    for(unsigned i=0;i<3;++i)s->bus[i]=r->fb_bus[i];return true;
}
static inline bool xbox_HdValid(const XboxHdSlots *s,const pb_present_ring_receipt *r){
    return s&&s->initialized&&s->pic[0]<3&&s->pic[1]<3&&s->pic[0]!=s->pic[1]&&xbox_HdShape(r)&&s->bus[0]==r->fb_bus[0]&&s->bus[1]==r->fb_bus[1]&&s->bus[2]==r->fb_bus[2];
}
// The single producer never queues a second generation until the first is
// positively retired. Its label need not equal SDK's auto-rotating back index.
static inline int xbox_HdPoll(XboxHdSlots *s,const pb_present_ring_receipt *r){
    if(!xbox_HdValid(s,r))return XHD_BAD;
    if(r->debug)return XHD_WAIT; // debug retains its independent framebuffer; no speculative handback
    unsigned scan=xbox_HdScan(r);if(scan>=3)return XHD_BAD;
    if(s->pend_slot==XHD_NONE)return xbox_HdEmpty(r)&&r->published==s->published&&r->retired==s->retired&&scan==s->scan?XHD_GO:XHD_BAD;
    unsigned q=s->pend_slot,next=(s->published+1u)%3u;
    if(r->published==s->published&&r->retired==s->retired&&xbox_HdEmpty(r)&&scan==s->scan)return XHD_WAIT; // callback not yet admitted
    if(r->published!=next||r->label[s->published]!=q)return XHD_BAD;
    if(r->retired==s->retired&&r->ready[s->published]&&(scan==s->scan||scan==q))return XHD_WAIT;
    // A matching GPU callback alone is inadequate. DPC consumes the slot
    // only after the IRQ physically selected it; distinct prior scan + a real
    // later vblank disambiguate repeat addresses and modulo-three wrap.
    const uint32_t elapsed=r->vbl-s->vbl;
    if(!xbox_HdEmpty(r)||r->retired!=next||scan!=q||scan==s->scan||!elapsed||elapsed>=0x80000000u)return XHD_BAD;
    s->pend_slot=XHD_NONE;s->published=next;s->retired=next;s->scan=q;return XHD_GO;
}
static inline int xbox_HdPlan(XboxHdSlots *s,const pb_present_ring_receipt *r,unsigned logical,unsigned full,XboxHdWrite *p){
    if(!p||logical>=2||full>1||!s||s->writing||s->generation==UINT64_MAX)return XHD_BAD;
    int v=xbox_HdPoll(s,r);if(v!=XHD_GO)return v;
    const unsigned old=s->pic[logical];if(!full&&!s->valid[logical])return XHD_BAD;
    unsigned dst=old;if(old==s->scan){for(dst=0;dst<3&& (dst==s->pic[0]||dst==s->pic[1]||dst==s->scan);++dst){}if(dst>=3)return XHD_WAIT;}
    *p=(XboxHdWrite){.logical=logical,.oldslot=old,.dst=dst,.copy=(dst!=old&&!full),.generation=s->generation,.whole=full};return XHD_GO;
}
// Claim before copying/rendering. Runtime proves actual COW source retirement
// and GPU/CPU memory visibility, then commits only after original end fence.
static inline bool xbox_HdBegin(XboxHdSlots *s,const pb_present_ring_receipt *r,const XboxHdWrite *p){
    XboxHdWrite q;if(!p||xbox_HdPlan(s,r,p->logical,p->whole,&q)!=XHD_GO||p->generation!=q.generation||p->oldslot!=q.oldslot||p->dst!=q.dst||p->copy!=q.copy)return false;
    s->claim=q;s->writing=1;return true;
}
static inline bool xbox_HdEnd(XboxHdSlots *s,const XboxHdWrite *p,bool completed){
    if(!s||!p||!s->writing||p->logical>=2||p->oldslot!=s->pic[p->logical]||p->generation!=s->generation||p->dst>=3||p->dst==s->scan||p->dst==s->pic[p->logical^1u])return false;
    const XboxHdWrite *q=&s->claim;
    if(p->generation!=q->generation||p->oldslot!=q->oldslot||p->dst!=q->dst||p->logical!=q->logical||p->copy!=q->copy||p->whole!=q->whole)return false;
    s->writing=0;s->claim=(XboxHdWrite){0};++s->generation;if(completed){s->pic[p->logical]=p->dst;s->valid[p->logical]=1;}else if(p->dst==p->oldslot)s->valid[p->logical]=0;
    return completed;
}
// Result 2 means an unchanged already-visible logical repaint needs a native
// spare copy: do not pretend re-queueing its unchanged CRT address is a flip.
static inline int xbox_HdShowPlan(XboxHdSlots *s,const pb_present_ring_receipt *r,unsigned logical){
    if(!s||logical>=2||s->writing||!s->valid[logical]||s->generation==UINT64_MAX)return XHD_BAD;
    int v=xbox_HdPoll(s,r);if(v!=XHD_GO)return v;return s->pic[logical]==s->scan?2:XHD_GO;
}
// Call only immediately after a real successful enqueue. A BUSY return from
// the SDK must never create a ticket. Use the pre-enqueue snapshot, not a later
// sample that could already contain the GPU callback.
static inline bool xbox_HdIssued(XboxHdSlots *s,const pb_present_ring_receipt *before,unsigned logical){
    if(xbox_HdShowPlan(s,before,logical)!=XHD_GO)return false;
    s->pend_slot=s->pic[logical];s->vbl=before->vbl;++s->generation;return true;
}
