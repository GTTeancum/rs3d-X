// Link two builds of the real native texture update function. Geometry/media
// are not involved. Exercise writes and preserved bytes, same fence count,
// rectangle rejection, nullable sources, and overlapping source/target order.
#include "xbox/nv2a_draw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern bool reference_upload(XboxNvTexture*,uint32_t,uint32_t,uint32_t,uint32_t,const uint8_t*,uint32_t);
extern bool cursor_upload(XboxNvTexture*,uint32_t,uint32_t,uint32_t,uint32_t,const uint8_t*,uint32_t);
bool texture_initialized;
unsigned fence_ref,fence_cursor;
void retire_ref(void){++fence_ref;}void retire_cursor(void){++fence_cursor;}
enum { S=1024, GUARD=24, P=S*4+64 };
static uint32_t a[S*(S+16)+2*GUARD],b[S*(S+16)+2*GUARD];
static uint8_t source[P*S];
static uint64_t pixels,compared;
static unsigned cases,failed,foreign,linear,bad,alias,rng=33;
static unsigned next(void){rng=rng*1664525u+1013904223u;return rng;}
static void check(unsigned w,unsigned h,bool sw,unsigned x,unsigned y,unsigned width,unsigned height,
                  unsigned pitch,bool use_alias,bool valid,bool null_src)
{
    unsigned tw=sw?w:((w+15)&~15u), bytes=tw*h*4+2*GUARD*4;
    // Slot widths of deliberately invalid descriptors need not cover a valid
    // non-power-of-two Morton rectangle, so pass only a tiny in-range subrect.
    memset(a,0xcd,bytes);memset(b,0xcd,bytes);
    if(use_alias){for(unsigned i=0;i<tw*h;i++)a[GUARD+i]=b[GUARD+i]=next();}
    XboxNvTexture r={a+GUARD,w,h,tw*4,sw},c={b+GUARD,w,h,tw*4,sw};
    const uint8_t *p=use_alias?(const uint8_t *)(a+GUARD):source+1,*q=use_alias?(const uint8_t *)(b+GUARD):source+1;
    unsigned oldr=fence_ref,oldc=fence_cursor;
    bool er=reference_upload(&r,x,y,width,height,null_src?NULL:p,pitch);
    bool ec=cursor_upload(&c,x,y,width,height,null_src?NULL:q,pitch);
    if(er!=valid||ec!=valid||fence_ref-oldr!=(unsigned)valid||fence_cursor-oldc!=(unsigned)valid||memcmp(a,b,bytes)){
       if(!failed)fprintf(stderr,"mismatch w%u h%u x%u y%u rect%ux%u live%d\n",w,h,x,y,width,height,texture_initialized);failed++;
    }
    ++cases;compared+=bytes;if(valid)pixels+=(uint64_t)width*height;else ++bad;
    if(!sw)++linear;else if((w&(w-1))||(h&(h-1)))++foreign;if(use_alias)++alias;
}
int main(void)
{
    for(unsigned i=0;i<sizeof source;i++)source[i]=next()>>24;
    texture_initialized=true;
    for(unsigned w=1;w<=S;w*=2)for(unsigned h=1;h<=S;h*=2){
        check(w,h,true,0,0,w,h,w*4+12,false,true,false);
        check(w,h,true,w-1,h-1,1,1,4,false,true,false);
        for(unsigned k=0;k<12;k++){
            unsigned x=next()%w,y=next()%h,nx=1+next()%(w-x),ny=1+next()%(h-y);
            check(w,h,true,x,y,nx,ny,nx*4+next()%21,false,true,false);
        }
        if(w<=32&&h<=32)check(w,h,true,0,0,w,h,w*4,true,true,false);
        check(w,h,true,w,0,1,1,4,false,false,false);
        check(w,h,true,0,h,1,1,4,false,false,false);
        check(w,h,true,0,0,w,h,w*4-1,false,false,false);
        check(w,h,true,0,0,w,h,w*4,false,false,true);
    }
    for(unsigned w=7;w<100;w+=9)for(unsigned h=2;h<80;h+=7){
        check(w,h,false,1,1,w-1,h-1,w*4,false,true,false);
        check(w,h,true,0,0,1,1,4,false,true,false);  // unchanged fallback
    }
    texture_initialized=false;check(4,4,true,0,0,1,1,4,false,false,false);
    printf("cases=%u accepted=%u refused=%u full-compared-bytes=%llu written-texels=%llu linear=%u unqualified=%u alias=%u fences=%u/%u failures=%u\n",
        cases,cases-bad,bad,(unsigned long long)compared,(unsigned long long)pixels,linear,foreign,alias,fence_ref,fence_cursor,failed);
    return failed?1:0;
}
