// Included after pbkit (or the donor-free test provider).
#pragma once
#include <stdint.h>

// This is not a private push-buffer encoder. The real pbkit method writer
// still owns header encoding, debug limits, cursor checks and begin/end
// diagnostics. Skip only pb_push1 and pb_push1_to, whose pinned SDK bodies
// forward to this writer, store one payload and advance two DWORDs.
static inline uint32_t *xbox_TextureMethodWrite1(uint32_t *p,uint32_t method,uint32_t value)
{
    pb_push_to(SUBCH_3D,p,method,1);
    p[1]=value;
    return p+2;
}
