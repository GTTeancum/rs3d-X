#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Equality only: preserve every byte (including padding and floating-point
// object representations) of the render key. No typed/unaligned aliasing,
// no reads beyond the caller's exact range. Constant-size calls inline the
// small copies even under NXDK's freestanding compiler settings.
static inline bool xbox_DrawKeyEqual(const void *a,const void *b,size_t n)
{
    const unsigned char *l=a,*r=b;
    while(n>=16){
        uint32_t x0,x1,x2,x3,y0,y1,y2,y3;
        __builtin_memcpy(&x0,l,4); __builtin_memcpy(&y0,r,4);
        __builtin_memcpy(&x1,l+4,4); __builtin_memcpy(&y1,r+4,4);
        __builtin_memcpy(&x2,l+8,4); __builtin_memcpy(&y2,r+8,4);
        __builtin_memcpy(&x3,l+12,4); __builtin_memcpy(&y3,r+12,4);
        if((x0^y0)|(x1^y1)|(x2^y2)|(x3^y3))return false;
        l+=16;r+=16;n-=16;
    }
    while(n>=4){
        uint32_t x,y;
        __builtin_memcpy(&x,l,4);__builtin_memcpy(&y,r,4);
        if(x!=y)return false;
        l+=4;r+=4;n-=4;
    }
    while(n--){if(*l++!=*r++)return false;}
    return true;
}
