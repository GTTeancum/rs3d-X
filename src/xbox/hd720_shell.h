// Native HD scene pixels must survive a 640×480 software *overlay*. Values
// unchanged by the CPU are transparent. Point lookup preserves authored
// 16/32-bit logical pixels; no 640×480 copy of a gameplay frame is presented.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
enum {XHS_W=640,XHS_H=480,XHS_N=640*480,XHS_LEFT=160,XHS_RIGHT=1120};
static inline unsigned xbox_HdLogicalCenter(unsigned i){return (6u*i+3u)/4u;}
static inline unsigned xbox_HdDirtyRGBA(const uint8_t *now,const uint8_t *before,uint8_t *out,unsigned count,unsigned bpp){
    if(!now||!before||!out||(bpp!=16&&bpp!=32))return 0;
    unsigned dirty=0;
    // 'before' may be the same allocation as RGBA out. Save each original
    // value before writing, and go high-to-low when expanding RGB565.
    for(unsigned i=count;i--;){
        uint32_t c,d;if(bpp==16){uint16_t x,y;memcpy(&x,now+2*i,2);memcpy(&y,before+2*i,2);c=x;d=y;}
        else{memcpy(&c,now+4*i,4);memcpy(&d,before+4*i,4);c&=0xffffff;d&=0xffffff;}
        const bool change=c!=d;uint8_t *p=out+4*i;
        if(bpp==16){uint32_t r=c>>11,g=(c>>5)&63,b=c&31;
            p[0]=(uint8_t)(r<<3|r>>2);p[1]=(uint8_t)(g<<2|g>>4);p[2]=(uint8_t)(b<<3|b>>2);}
        else{p[0]=(uint8_t)(c>>16);p[1]=(uint8_t)(c>>8);p[2]=(uint8_t)c;}
        p[3]=change?255:0;dirty+=change;
    }
    return dirty;
}
