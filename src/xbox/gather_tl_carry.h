// D3D6 TL vertex carry for the native clip-space polygon gatherer.
// Caller immediately replaces XYZRHW for every corner, UV when textured,
// and diffuse when flat. Preserve the *bits* of every other field; the fog
// factor is the high byte of specular and must not be recomputed or cleared.
#pragma once
#include <stdbool.h>
#include <stdint.h>
static inline void xbox_GatherTLCarry(void *dst,const void *src,bool textured,bool gouraud)
{
    uint8_t *d=dst;const uint8_t *s=src;
    if (gouraud)
        __builtin_memcpy(d+16,s+16,8); // diffuse and specular
    else
        __builtin_memcpy(d+20,s+20,4); // specular only
    if (!textured)
        __builtin_memcpy(d+24,s+24,8); // old tu,tv remain observable in the queue
}
