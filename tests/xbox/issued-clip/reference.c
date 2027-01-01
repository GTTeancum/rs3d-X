// Independent copy of the complete public input predicate for paired fenv runs.
#include "xbox/modern_submit.h"
#include "xbox/float_bits.h"
bool rs_issued_clip_reference(const D3DTLVERTEX *v,uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        if (!xbox_Finite32(v[i].sx) || !xbox_Finite32(v[i].sy) || !xbox_Finite32(v[i].sz) ||
            !xbox_Finite32(v[i].rhw) || v[i].rhw <= 0 || v[i].sz < 0 || v[i].sz > 1 ||
            !xbox_Finite32(v[i].tu) || !xbox_Finite32(v[i].tv))
            return false;
    return true;
}
