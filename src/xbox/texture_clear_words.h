// Only for the newly acquired, still unpublished linear/WC texture backing.
// False means no write: the unchanged caller will perform the original clear.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#if defined(RS3D_NV2A_TEXTURE_CLEAR_WORDS) && (defined(__i386__) || defined(__x86_64__)) && (defined(__clang__) || defined(__GNUC__))
#define XBOX_NATIVE_TEXTURE_CLEAR_WORDS 1
#endif
static inline bool xbox_TryZeroTextureWords(void *memory,size_t bytes)
{
#if defined(XBOX_NATIVE_TEXTURE_CLEAR_WORDS)
    if(!memory||!bytes||((uintptr_t)memory&3u)||(bytes&3u))return false;
    // The flat x86 C ABI, also used by compiler-emitted REP MOVSL elsewhere
    // in this renderer, requires forward string operations (DF clear).
    // Never touch the tail, neighbors, or any external cache/queue state.
    void *out=memory;size_t n=bytes/4;
    __asm__ volatile("rep stosl" : "+D"(out),"+c"(n) : "a"(0u) : "memory");
    return true;
#else
    (void)memory;(void)bytes;return false;
#endif
}
