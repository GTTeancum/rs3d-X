// Passive CPU metadata. No register reads, clocks, GPU state or fences.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "xbox/draw_key_equal.h"
typedef struct XboxScissorDemand {
    uint32_t draws,begins,blits,unknown,from_begin,from_blit,changed,same,hits;
} XboxScissorDemand;
enum { XBOX_SCISSOR_NONE=0,XBOX_SCISSOR_BEGIN=1,XBOX_SCISSOR_BLIT=2 };
typedef struct XboxScissorTracker { XboxScissorDemand count;unsigned reason; } XboxScissorTracker;
static inline void xbox_ScissorInc(uint32_t *p){if(*p!=UINT32_MAX)++*p;}
static inline void xbox_ScissorReset(XboxScissorTracker *s,unsigned reason){
    s->reason=reason;
    if(reason==XBOX_SCISSOR_BEGIN)xbox_ScissorInc(&s->count.begins);
    else if(reason==XBOX_SCISSOR_BLIT)xbox_ScissorInc(&s->count.blits);
}
static inline void xbox_ScissorSet(XboxScissorTracker *s,bool valid,const uint16_t current[4],const uint16_t previous[4]){
    xbox_ScissorInc(&s->count.draws);
    if(!valid){
        if(s->reason==XBOX_SCISSOR_BEGIN)xbox_ScissorInc(&s->count.from_begin);
        else if(s->reason==XBOX_SCISSOR_BLIT)xbox_ScissorInc(&s->count.from_blit);
        else xbox_ScissorInc(&s->count.unknown);
        s->reason=XBOX_SCISSOR_NONE;
    } else if(xbox_DrawKeyEqual(current,previous,8))xbox_ScissorInc(&s->count.same);
    else xbox_ScissorInc(&s->count.changed);
}
static inline void xbox_ScissorHit(XboxScissorTracker *s){
    xbox_ScissorInc(&s->count.draws);xbox_ScissorInc(&s->count.hits);
}
static inline XboxScissorDemand xbox_ScissorTake(XboxScissorTracker *s){
    // Deliberately retain the last invalidation reason across report windows.
    const XboxScissorDemand cur=s->count;s->count=(XboxScissorDemand){0};return cur;
}
XboxScissorDemand xbox_NvTakeScissorDemand(void);
