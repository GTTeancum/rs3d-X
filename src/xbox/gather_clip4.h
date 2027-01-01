// Native Xbox/Pentium III clip transform. The pinned scalar renderer uses SSE
// single-precision MULSS/ADDSS (not x87). Run four independent rows in SSE1
// lanes; never change the evaluation tree, rounding, or NaN operand priority.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <xmmintrin.h>

typedef struct XboxGatherClip4 {__m128 col[4];} XboxGatherClip4;
static inline bool xbox_GatherClip4Eligible(unsigned count)
{
    // Unmasked exceptions have an observable instruction/store order. Keep
    // the scalar path then; do not execute or even classify an operand here.
    return count>=4 && (_mm_getcsr()&0x1f80u)==0x1f80u;
}
static inline void xbox_GatherClip4Prepare(XboxGatherClip4 *p,const float m[16])
{
    __m128 x=_mm_loadu_ps(m), y=_mm_loadu_ps(m+4);
    __m128 z=_mm_loadu_ps(m+8), w=_mm_loadu_ps(m+12);
    _MM_TRANSPOSE4_PS(x,y,z,w);
    p->col[0]=x;p->col[1]=y;p->col[2]=z;p->col[3]=w;
}
static inline void xbox_GatherClip4Store(float *dst,const XboxGatherClip4 *p,
                                         float x,float y,float z)
{
    const __m128 xx=_mm_set1_ps(x), yy=_mm_set1_ps(y), zz=_mm_set1_ps(z);
    __m128 a=p->col[0],b=p->col[1],c=p->col[2];
    // Do not write this as reassociable expressions or rely on operand choice
    // for commutative intrinsics. Even masked multiple-NaN results retain
    // which NaN payload was selected by the pinned i386 scalar COFF.
    __asm__ volatile(
        "mulps %[xx],%[a]\n\t"
        "mulps %[yy],%[b]\n\t"
        "addps %[b],%[a]\n\t"
        "mulps %[zz],%[c]\n\t"
        "addps %[w],%[c]\n\t"
        "addps %[a],%[c]"
        :[a]"+&x"(a),[b]"+&x"(b),[c]"+&x"(c)
        :[xx]"xm"(xx),[yy]"xm"(yy),[zz]"xm"(zz),[w]"xm"(p->col[3]));
    _mm_storeu_ps(dst,c);
}
