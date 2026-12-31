#pragma once
// Private opt-in receipt only; never read by the flight-controller replay.
#include <stdint.h>
typedef struct RsEscortHitReceipt {
    void *message;
    struct GameObj *receiver;
    struct AiRec *ai;
    unsigned frame, source, seq, dest, shooter, contact, req, writes;
} RsEscortHitReceipt;
extern RsEscortHitReceipt *rs3d_TestHitScope;
static inline int rs3d_TestDirectImpact(const RsEscortHitReceipt *t,unsigned list,unsigned msg,
                                        unsigned expected,void *data,unsigned objid)
{
    return t && t->message==data && msg==expected && list==t->dest && objid==t->dest;
}
