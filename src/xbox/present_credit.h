// Optional ownership proof for the three stock 640x480x32 pbkit framebuffers.
// Pure single-render-owner model; physical addresses and IRQ observations come
// from the caller. It neither enqueues work nor touches hardware or game time.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { XBOX_PACE_COUNT=3, XBOX_PACE_SPAN=640u*480u*4u };
typedef struct XboxPaceScan {uint32_t tick,address;bool stable;} XboxPaceScan;
typedef enum XboxPaceOwner {
    XBOX_PACE_NEW, XBOX_PACE_QUEUED, XBOX_PACE_SHOWN, XBOX_PACE_RETIRED,
    XBOX_PACE_UNCERTAIN
} XboxPaceOwner;
typedef struct XboxPaceSlot {uint32_t sequence,tick;XboxPaceOwner owner;} XboxPaceSlot;
typedef struct XboxPaceState {
    XboxPaceSlot slot[XBOX_PACE_COUNT];
    uint32_t base,sequence;
    unsigned next,last;
    bool valid,unused_credit;
} XboxPaceState;

static inline bool xbox_PaceNewTick(uint32_t a,uint32_t b)
{
    // Counter wrap, reset or implausibly old data never grants a credit.
    return a>b && a-b<=UINT32_C(0x7fffffff);
}
static inline int xbox_PaceIndex(const XboxPaceState *s,uint32_t address)
{
    // The pinned SDK allocates all three distinct surfaces in one contiguous
    // block. Verify the actual next physical address again at begin + enqueue.
    if(!s->valid || address<s->base)return -1;
    const uint32_t delta=address-s->base;
    if(!delta)return 0;
    if(delta==XBOX_PACE_SPAN)return 1;
    if(delta==2u*XBOX_PACE_SPAN)return 2;
    return -1;
}
static inline void xbox_PaceInit(XboxPaceState *s,unsigned w,unsigned h,unsigned pitch,
                                 XboxPaceScan front,uint32_t actual_back)
{
    *s=(XboxPaceState){0};
    // 2560 is itself a pinned GPU tile pitch. Other pitches/modes, reset
    // values and non-stock addressability must keep the ordinary SDK wait.
    if(w!=640 || h!=480 || pitch!=2560 || !front.stable || !front.address ||
       (front.address&0x3fffu) || front.address>0x03ffb000u-(3u*XBOX_PACE_SPAN-1u) ||
       actual_back!=front.address+XBOX_PACE_SPAN)return;
    s->valid=true;s->base=front.address;s->next=1;s->slot[0].owner=XBOX_PACE_SHOWN;
}
static inline void xbox_PaceObserve(XboxPaceState *s,XboxPaceScan scan)
{
    if(!s->valid || !scan.stable)return;
    const int i=xbox_PaceIndex(s,scan.address);
    // A stable foreign scanout means someone else owns the display.
    // No guess or automatic rearm; fresh native initialization is required.
    if(i<0){s->valid=false;return;}
    XboxPaceSlot *p=&s->slot[i];
    if(p->owner==XBOX_PACE_NEW || p->owner==XBOX_PACE_RETIRED){
        // Unqueued or already-retired address appeared: discard this session.
        s->valid=false;return;
    }
    if(p->owner==XBOX_PACE_QUEUED && xbox_PaceNewTick(scan.tick,p->tick))
        p->owner=XBOX_PACE_SHOWN;
    if(p->owner!=XBOX_PACE_SHOWN)return;
    // A *certified* selection of a newer submission is also a retirement
    // proof for each older submission: the SDK ISR selects only the FIFO
    // head and DPC advances that head only after PCRTC_START matches. Do
    // not call the older pixel values witnessed; only their ownership ended.
    for(unsigned j=0;j<XBOX_PACE_COUNT;++j){
        XboxPaceSlot *q=&s->slot[j];
        if((int)j!=i && q->owner!=XBOX_PACE_NEW && q->sequence<p->sequence)
            q->owner=XBOX_PACE_RETIRED;
    }
}
static inline void xbox_PaceSubmitted(XboxPaceState *s,uint32_t actual_back,
                                      XboxPaceScan before,XboxPaceScan after)
{
    if(!s->valid)return;
    // Called only AFTER pb_finished returns success. Busy retries and rejected
    // presents never mint a generation. The queue is empty at pb_init.
    const int index=xbox_PaceIndex(s,actual_back);
    if(index<0 || (unsigned)index!=s->next || s->sequence==UINT32_MAX){
        s->valid=false;return;
    }
    xbox_PaceObserve(s,before);
    if(!s->valid)return;
    XboxPaceSlot *p=&s->slot[index];
    // An earlier instance of this exact physical address must have retired
    // (or never existed). Also require that the CRT showed something else
    // immediately before submission. Equality alone cannot detect ABA.
    const bool distinct=before.stable && before.address!=actual_back;
    const bool clean=p->owner==XBOX_PACE_NEW || p->owner==XBOX_PACE_RETIRED;
    const bool stable_order=before.stable && after.stable && after.tick>=before.tick &&
                            after.tick-before.tick<=UINT32_C(0x7fffffff);
    p->sequence=++s->sequence;p->tick=after.tick;
    p->owner=clean&&distinct&&stable_order ? XBOX_PACE_QUEUED:XBOX_PACE_UNCERTAIN;
    s->last=(unsigned)index;s->next=(s->last+1u)%XBOX_PACE_COUNT;s->unused_credit=true;
    xbox_PaceObserve(s,after);
}
static inline bool xbox_PaceTake(XboxPaceState *s,bool authored_copy,uint32_t actual_back,XboxPaceScan now)
{
    const bool available=s->unused_credit;
    s->unused_credit=false; // once per accepted present, including fallbacks
    xbox_PaceObserve(s,now);
    if(!authored_copy || !s->valid || !available || !now.stable)return false;
    const int dst=xbox_PaceIndex(s,actual_back);
    if(dst<0 || (unsigned)dst!=s->next){s->valid=false;return false;}
    const XboxPaceSlot *p=&s->slot[s->last],*q=&s->slot[dst];
    return p->owner==XBOX_PACE_SHOWN && p->sequence==s->sequence &&
           xbox_PaceNewTick(now.tick,p->tick) && xbox_PaceIndex(s,now.address)==(int)s->last &&
           actual_back!=now.address && (q->owner==XBOX_PACE_NEW || q->owner==XBOX_PACE_RETIRED);
}
