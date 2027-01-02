// Exact opaque CI4/CI8 base-level storage plan for the NV2A. Raw source is
// one index per texel, as produced by the existing original converter.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef struct {uint32_t index,pal_at,total,base_pages,p8_pages;} XboxIndex8Plan;
static inline bool xbox_Index8Plan(uint32_t w,uint32_t h,uint32_t srcbytes,uint32_t entries,XboxIndex8Plan *out){
    if(!out||w<16||h<16||w>1024||h>1024||(w&(w-1))||(h&(h-1))||(entries!=16&&entries!=256))return false;
    const uint32_t n=w*h, po=(n+63u)&~63u, z=po+1024u;
    const uint32_t a=(4u*n+4095u)/4096u,b=(z+4095u)/4096u;
    if(srcbytes!=n||b>=a)return false; // no smaller physical allocation: retain exact old path
    *out=(XboxIndex8Plan){n,po,z,a,b};return true;
}
static inline bool xbox_Index8Overlap(const void *a,size_t an,const void *b,size_t bn){
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return x>=y?x-y<bn:y-x<an;
}
static inline bool xbox_Index8Source(void *dst,uint32_t capacity,const uint8_t *idx,uint32_t n,
                                    const uint8_t *pal,uint32_t entries,uint32_t w,uint32_t h,XboxIndex8Plan *o){
    return dst&&idx&&pal&&xbox_Index8Plan(w,h,n,entries,o)&&capacity==o->total&&(((uintptr_t)dst&63u)==0)&&
           !xbox_Index8Overlap(dst,capacity,idx,n)&&!xbox_Index8Overlap(dst,capacity,pal,entries*3u);
}
static inline void xbox_Index8Store(uint8_t *dst,const XboxIndex8Plan *p,uint32_t w,uint32_t h,
                                    const uint8_t *idx,const uint8_t *pal,uint32_t entries){
    // Alternate address bits for a rectangle until only its long axis remains.
    uint32_t xm=0,ym=0,d=1;
    for(uint32_t b=1;b<w||b<h;b<<=1){if(b<w){xm|=d;d<<=1;}if(b<h){ym|=d;d<<=1;}}
    uint32_t iy=0;
    for(uint32_t y=0;y<h;++y){uint32_t ix=0;for(uint32_t x=0;x<w;++x){
        dst[iy|ix]=*idx++;ix=(ix-xm)&xm;
    }iy=(iy-ym)&ym;}
    // Exactly modern_tex.c:Upload: for j>=palCount use entry zero, not index
    // modulo/palette-size truncation. All 256 entries exist in device memory.
    uint32_t *lut=(uint32_t*)(void*)(dst+p->pal_at);
    for(uint32_t j=0;j<256;++j){const uint8_t *c=pal+3u*(j<entries?j:0);
        lut[j]=0xff000000u|((uint32_t)c[0]<<16)|((uint32_t)c[1]<<8)|c[2];}
}
