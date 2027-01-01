#include "xbox/modern_submit.h"
#include "xbox/float_bits.h"
#include "xbox/issued_clip_checks.h"
// Separate TU from reference.c and callers. Inputs to the private path must
// satisfy the real clipper's finite x/y postcondition.
bool rs_issued_clip_checked(const D3DTLVERTEX *v,uint32_t n){return issued_clip_valid(v,n);}
