// Bit copy of one complete 32-byte D3D6 transformed/lit vertex. The packed
// native queue has a 36-byte stride: never assume 16-byte source or target
// alignment. SSE1 MOVUPS moves bits without examining any float payload.
#pragma once
#include <stdint.h>
typedef float XboxGatherCopyLane4 __attribute__((vector_size(16)));
typedef uint8_t XboxGatherCopy16[16];
static inline void xbox_GatherCopyTL32(void *dst,const void *src)
{
    uint8_t *d=dst;const uint8_t *s=src;
    XboxGatherCopyLane4 lo,hi;
    // Load both halves before either store. Besides true self-copies this
    // protects partial overlap without touching bytes beyond this vertex.
    __asm__ volatile(
        "movups %[s0],%[lo]\n\t" "movups %[s1],%[hi]\n\t"
        "movups %[lo],%[d0]\n\t" "movups %[hi],%[d1]"
        :[lo]"=&x"(lo),[hi]"=&x"(hi),
         [d0]"=m"(*(XboxGatherCopy16 *)(d+0)),[d1]"=m"(*(XboxGatherCopy16 *)(d+16))
        :[s0]"m"(*(const XboxGatherCopy16 *)(s+0)),[s1]"m"(*(const XboxGatherCopy16 *)(s+16)));
}
