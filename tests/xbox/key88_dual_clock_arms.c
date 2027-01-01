// Deliberately separate TU, no LTO. Call the two exact production implementations
// with the same ABI/constant extent. The third arm is a harness floor, never subtracted.
#include <stdint.h>
#include "xbox/draw_key_equal88.h"
#ifndef RS3D_KEY88_SSE1
#error This fixture must exercise the real SSE1 code, not its fallback.
#endif
__attribute__((noinline)) uint32_t key88_bench_old(const void*a,const void*b){return xbox_DrawKeyEqual(a,b,88);}
__attribute__((noinline)) uint32_t key88_bench_new(const void*a,const void*b){return xbox_DrawKeyEqual88(a,b);}
__attribute__((noinline)) uint32_t key88_bench_floor(const void*a,const void*b){return a!=b;}
