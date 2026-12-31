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
    // NXDK builds freestanding: the ordinary libc name can emit an actual
    // call for each four-byte test. Express exactly the same alias-safe bit
    // copy explicitly; do not substitute a float comparison or type pun.
#if defined(RS3D_NV2A_INLINE_FINITE_BITS)
    __builtin_memcpy(&bits,&f,sizeof bits);
#else
    memcpy(&bits,&f,sizeof bits);
#endif
    return (bits&0x7f800000u)!=0x7f800000u;
#else
    return isfinite(f);
#endif
}

// For already finite coordinates and positive, finite bounds, PDCLib's
// fminf(hi,fmaxf(0,x)) yields +0 for either signed zero and otherwise
// the bounded value. The explicit finite admission remains at the caller.
static inline float xbox_ClampFinite(float x,float hi)
{
#if defined(RS3D_FAST_CLAMP)
    return x<=0.0f?0.0f:x>=hi?hi:x;
#else
    return fminf(hi,fmaxf(0.0f,x));
#endif
}
// Original interpolated color/fog quantization. PDCLib max(0,NaN) is 0;
// the positive-range cast has the same result as floor. Force binary32
// rounding of the addition, just as the original floorf argument does.
static inline unsigned xbox_QuantizeByte(float x)
{
#if defined(RS3D_FAST_CLAMP)
    const float clamped=!(x>0.0f)?0.0f:x>=255.0f?255.0f:x;
    volatile float rounded=clamped+0.5f;
    return (unsigned)rounded;
#else
    return (unsigned)floorf(fminf(255.0f,fmaxf(0.0f,x))+0.5f);
#endif
}
