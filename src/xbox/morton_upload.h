// CPU upload to owned 32-bit NV2A rectangular power-of-two Morton storage.
// Caller already validated rectangle, pitch, source and target ownership
// and retired pending GPU reads. Neither ordering nor lifetime changes.
#pragma once
#include <stdint.h>
#include <stdbool.h>
static inline bool xbox_MortonUpload(uint32_t *dst,uint32_t w,uint32_t h,
                                     uint32_t x,uint32_t y,uint32_t width,uint32_t height,
                                     const uint8_t *rgba,uint32_t pitch)
{
    if(!w||!h||w>1024||h>1024||(w&(w-1))||(h&(h-1)))return false;
    uint32_t xm=0,ym=0,first_x=0,iy=0,d=1;
    for(uint32_t b=1;b<w||b<h;b<<=1){
        if(b<w){xm|=d;if(x&b)first_x|=d;d<<=1;}
        if(b<h){ym|=d;if(y&b)iy|=d;d<<=1;}
    }
    for(uint32_t r=0;r<height;r++){
        const uint8_t *s=rgba+r*pitch;
        uint32_t ix=first_x;
        for(uint32_t c=0;c<width;c++,s+=4){
            uint32_t argb=((uint32_t)s[3]<<24)|((uint32_t)s[0]<<16)|((uint32_t)s[1]<<8)|s[2];
            dst[iy|ix]=argb;
            // Increment a binary counter in the positions belonging to X.
            // Borrow through the gap bits; retain only the owned positions.
            ix=(ix-xm)&xm;
        }
        iy=(iy-ym)&ym;
    }
    return true;
}
