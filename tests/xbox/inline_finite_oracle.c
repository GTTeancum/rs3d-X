// All test values are synthetic. No title assets, device setup or media.
#include <stdint.h>
#include <string.h>
#include "xbox/modern_clip.h"
#ifdef RS3D_FINITE_ON_XBOX
#include <windows.h>
#else
#include <stdio.h>
#include <time.h>
#endif
extern int bits_libc(const float*),bits_inline(const float*),bits_math(const float*);
bool xbox_ClipLibc(const ModernDraw*,const ModernVert*,D3DTLVERTEX*,uint32_t*);
bool xbox_ClipInline(const ModernDraw*,const ModernVert*,D3DTLVERTEX*,uint32_t*);
#include "clip_inputs.inc"
volatile uint32_t rs3d_finite_receipt[16];
#define R rs3d_finite_receipt
static uint32_t classified,finite_count;
static uint32_t tick(void) {
#ifdef RS3D_FINITE_ON_XBOX
    return GetTickCount();
#else
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000);
#endif
}
static int classify(uint32_t input) {
    float f;
    memcpy(&f,&input,4);
    int expected=((input>>23)&255u)!=255u;
    int a=bits_libc(&f),b=bits_inline(&f),c=bits_math(&f);
    uint32_t after;memcpy(&after,&f,4);
    if(a!=expected||b!=expected||c!=expected||after!=input){R[13]=input;return 0;}
    ++classified;finite_count+=(uint32_t)expected;return 1;
}
static int suite(void) {
    R[0]=0x46424f58u;R[1]=1;
#ifdef RS3D_FINITE_ON_XBOX
    enum {variants=257};
#else
    enum {variants=4096};
#endif
    const uint32_t fixed[]={0,1,2,0x003fffff,0x00400000,0x00400001,0x007ffffe,0x007fffff};
    for(uint32_t sign=0;sign<2;sign++)for(uint32_t e=0;e<256;e++){
        uint32_t prefix=(sign<<31)|(e<<23);
        for(uint32_t j=0;j<sizeof fixed/sizeof *fixed;j++)if(!classify(prefix|fixed[j])) return 2;
        for(uint32_t j=0;j<variants;j++){
            uint32_t mant=(j*0x5db129u+e*0x3b90c9u+sign*0xa79u)&0x7fffffu;
            if(!classify(prefix|mant))return 3;
        }
    }
#ifdef RS3D_FINITE_HOST_DEEP
    // Entire +/- subnormal/zero, +/- infinity, quiet and signalling NaN domains.
    for(uint32_t j=0;j<0x800000u;j++)if(!classify(j)||!classify(j|0x80000000u)
         ||!classify(j|0x7f800000u)||!classify(j|0xff800000u))return 4;
#endif
    R[2]=classified;R[3]=finite_count;R[1]=5;
    enum {N=50000};
    rng=0x30250f01u;
    uint32_t nfalse=0,nempty=0,none=0,nmore=0,digest=0;
    for(unsigned i=0;i<N;i++){
        ModernDraw d;ModernVert v[3];inputs(i,&d,v);
        D3DTLVERTEX a[XBOX_MODERN_CLIPPED_MAX],b[XBOX_MODERN_CLIPPED_MAX];
        memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
        uint32_t na=0x12345678,nb=na;
        bool ra=xbox_ClipLibc(&d,v,a,&na),rb=xbox_ClipInline(&d,v,b,&nb);
        if(ra!=rb||na!=nb||memcmp(a,b,sizeof a)){R[13]=i;return 6;}
        if(!ra)nfalse++;else if(!na)nempty++;else if(na==3)none++;else nmore++;
        digest=digest*1664525u+(ra?na:0x8765u);
    }
    R[4]=N;R[5]=nfalse;R[6]=nempty;R[7]=none;R[8]=nmore;R[9]=digest;R[1]=7;
    // Two identical input blocks per arm, in ABBA order. Component interval only.
    uint32_t t[2]={0},wanted=0;
    for(unsigned pass=0;pass<4;pass++){
        unsigned fast=(pass==1||pass==2);uint32_t hash=0; rng=0x30250f01u;
        uint32_t start=tick();
        for(unsigned i=0;i<N;i++){
            ModernDraw d;ModernVert v[3];inputs(i,&d,v);
            D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];uint32_t n=0;
            bool ok=fast?xbox_ClipInline(&d,v,out,&n):xbox_ClipLibc(&d,v,out,&n);
            hash=hash*1664525u+(ok?n:0x8765u);
        }
        t[fast]+=tick()-start;
        if(pass==0)wanted=hash;
        if(hash!=wanted||hash!=digest)return 8;
    }
    R[10]=t[0];R[11]=t[1];R[12]=4;R[14]=0;return 0;
}
int main(void) {
    int s=suite();R[1]=s?(unsigned)s:9u;R[15]=s?0x4641494cu:0x50415353u;
#ifdef RS3D_FINITE_ON_XBOX
    for(;;)Sleep(1000);
#else
    for(unsigned i=0;i<16;i++)printf("%u%c",R[i],i==15?'\n':' ');
    return s;
#endif
}
