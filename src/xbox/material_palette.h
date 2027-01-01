// Xbox-only packed RGB triples -> little-endian opaque RGBA8 lookup table.
// The caller has verified 16 or 256 canonical entries. An index outside a
// CI4 palette maps to entry zero, not modulo 16 and not transparent.
#pragma once
#include <stdint.h>
static inline void xbox_MaterialPalette(uint32_t out[256],const uint8_t *rgb,
                                        unsigned entries)
{
    unsigned i=0;
    for(;i+1<entries;i++){
        uint32_t value;
        // A following entry exists, so this unaligned native word always
        // stays within the provided palette. Its high byte is discarded.
        __builtin_memcpy(&value,rgb+3*i,sizeof value);
        out[i]=value|0xff000000u;
    }
    const uint8_t *last=rgb+3*i;
    out[i++]=(uint32_t)last[0]|(uint32_t)last[1]<<8|(uint32_t)last[2]<<16|0xff000000u;
    for(;i<256;i++)out[i]=out[0];
}
