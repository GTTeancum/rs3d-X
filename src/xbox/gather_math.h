// Exact CPU-side representations used by the Xbox triangle gatherer.
// The Xbox ABI and pinned renderer both use IEEE binary32 and an x87
// current-rounding-mode FISTP to a signed 32-bit integer for terrain colors.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <float.h>
#include <math.h>
_Static_assert(sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24 &&
               FLT_MAX_EXP==128, "Xbox gather needs IEEE binary32");

// Only ordinary values and signed zero take the integer fast path. Unusual
// operands retain the SDK's very same classification, including its x87
// handling of denormals and NaNs (even with altered exception masks).
static inline bool xbox_GatherNegativeZ(const float *z)
{
    uint32_t bits;
    __builtin_memcpy(&bits,z,sizeof bits);
    const uint32_t abs=bits&UINT32_C(0x7fffffff);
    if(abs && (abs-UINT32_C(0x00800000))>=UINT32_C(0x7f000000))
        return signbit(*z)!=0;
    return (bits>>31)!=0;
}

// Preserve the pinned scalar FLDS/FISTP (including x87 rather than MXCSR
// rounding). Keep the serial A,B,G,R stores visible in the original order,
// even when an application unmasks an exception during a later conversion.
static inline uint8_t xbox_GatherRoundTerrainByte(const float *value)
{
    int32_t rounded;
    __asm__ volatile("flds %1\n\tfistpl %0"
                     : "=m"(rounded) : "m"(*value) : "st", "memory");
    return (uint8_t)rounded;
}
static inline void xbox_GatherTerrainColor(uint8_t out[4], const float rgba[4])
{
    out[3] = xbox_GatherRoundTerrainByte(&rgba[3]);
    out[0] = xbox_GatherRoundTerrainByte(&rgba[2]);
    out[1] = xbox_GatherRoundTerrainByte(&rgba[1]);
    out[2] = xbox_GatherRoundTerrainByte(&rgba[0]);
}
