// Fixed-extent Xbox reservation key only. Do not call for a general span.
#pragma once
#include "xbox/draw_key_equal.h"
#if (defined(__i386__) || defined(__x86_64__)) && defined(__SSE__) && (defined(__clang__) || defined(__GNUC__))
#define RS3D_KEY88_SSE1 1
#endif
static inline bool xbox_DrawKeyEqual88(const void *lhs,const void *rhs)
{
#ifdef RS3D_KEY88_SSE1
    // Follow the old comparator's exact read boundaries: five 16-byte tests,
    // then two 4-byte tests, stopping immediately on the first unequal group.
    // MOVUPS tolerates unaligned inputs. Old PIII has SSE1 but not SSE2:
    // XOR/OR/shuffle bits (never compare them as floats), reducing all four
    // complete words to one raw integer. Do not use MOVMSKPS (sign bits only),
    // MOVD from XMM (SSE2), MMX/x87, or read any byte beyond offset 87.
    uint32_t folded,equal;
#define RS3D_KEY88_BLOCK(off) \
    "movups " #off "(%[l]), %%xmm0\n\t" \
    "movups " #off "(%[r]), %%xmm1\n\t" \
    "xorps %%xmm1, %%xmm0\n\t" \
    "movhlps %%xmm0, %%xmm1\n\t" \
    "orps %%xmm1, %%xmm0\n\t" \
    "movaps %%xmm0, %%xmm1\n\t" \
    "shufps $0x55, %%xmm1, %%xmm1\n\t" \
    "orps %%xmm1, %%xmm0\n\t" \
    "movss %%xmm0, %[bits]\n\t" \
    "cmpl $0, %[bits]\n\t" \
    "jne 8f\n\t"
    __asm__ volatile(
        RS3D_KEY88_BLOCK(0) RS3D_KEY88_BLOCK(16) RS3D_KEY88_BLOCK(32)
        RS3D_KEY88_BLOCK(48) RS3D_KEY88_BLOCK(64)
        "movl 80(%[l]), %[v]\n\t"
        "cmpl 80(%[r]), %[v]\n\t"
        "jne 8f\n\t"
        "movl 84(%[l]), %[v]\n\t"
        "cmpl 84(%[r]), %[v]\n\t"
        "jne 8f\n\t"
        "movl $1, %[v]\n\t"
        "jmp 9f\n"
        "8: xorl %[v], %[v]\n"
        "9:"
        : [v]"=&r"(equal),[bits]"=m"(folded) : [l]"r"(lhs),[r]"r"(rhs)
        : "xmm0","xmm1","cc","memory");
#undef RS3D_KEY88_BLOCK
    return equal!=0;
#else
    return xbox_DrawKeyEqual(lhs,rhs,88);
#endif
}
