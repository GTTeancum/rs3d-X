// One stock console scanout mode. No image allocation, conversion or scaling.
#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { XBOX_SHOW_W=640, XBOX_SHOW_H=480, XBOX_SHOW_PITCH=2560,
       XBOX_SHOW_BYTES=XBOX_SHOW_H*XBOX_SHOW_PITCH, XBOX_SHOW_ALIGN=0x4000,
       XBOX_SHOW_LIMIT=0x03ffb000, XBOX_SHOW_FMT3D=8, XBOX_SHOW_FMT2D=10,
       XBOX_SHOW_SURF2D=17, XBOX_SHOW_NULL=18 };
static inline bool xbox_FinalBlitRange(uint32_t bus)
{
    return bus && !(bus&(XBOX_SHOW_ALIGN-1u)) && bus<=XBOX_SHOW_LIMIT-XBOX_SHOW_BYTES;
}
static inline bool xbox_FinalBlitQualified(uint32_t w,uint32_t h,uint32_t pitch,uint32_t fmt,
                                          uint32_t src,uint32_t dst)
{
    if(w!=XBOX_SHOW_W || h!=XBOX_SHOW_H || pitch!=XBOX_SHOW_PITCH ||
       fmt!=XBOX_SHOW_FMT3D || !xbox_FinalBlitRange(src) || !xbox_FinalBlitRange(dst))return false;
    return src+XBOX_SHOW_BYTES<=dst || dst+XBOX_SHOW_BYTES<=src;
}
