// IEEE-754 binary32 classification for the native Xbox geometry boundary.
// The pinned PDCLib isfinite(float) invokes x87 FXAM/fstsw for each call;
// the same value classification can be made directly from the exponent.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <float.h>
#include <string.h>
#include <math.h>
_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 && FLT_MAX_EXP==128,
               "Xbox geometry requires IEEE-754 binary32");
static inline bool xbox_Finite32(float f)
{
#if defined(RS3D_FAST_FINITE)
    uint32_t bits;
    memcpy(&bits,&f,sizeof bits);
    return (bits&0x7f800000u)!=0x7f800000u;
#else
    return isfinite(f);
#endif
}
