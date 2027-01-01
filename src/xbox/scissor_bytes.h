// Native CPU arrays only, never a write-combined aperture or GPU register.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#if defined(RS3D_NV2A_INLINE_SCISSOR_BYTES) && defined(__has_builtin)
# if __has_builtin(__builtin_memcpy_inline)
#  define XBOX_HAVE_INLINE_SCISSOR_BYTES 1
# endif
#endif
#if defined(XBOX_HAVE_INLINE_SCISSOR_BYTES)
#include "xbox/draw_key_equal.h"
#endif
static inline void xbox_CopyScissor(uint16_t dst[4],const uint16_t src[4])
{
#if defined(XBOX_HAVE_INLINE_SCISSOR_BYTES)
    __builtin_memcpy_inline(dst,src,4*sizeof *src);
#else
    memcpy(dst,src,4*sizeof *src);
#endif
}
static inline bool xbox_EqualScissor(const uint16_t a[4],const uint16_t b[4])
{
#if defined(XBOX_HAVE_INLINE_SCISSOR_BYTES)
    return xbox_DrawKeyEqual(a,b,4*sizeof *a);
#else
    return !memcmp(a,b,4*sizeof *a);
#endif
}
