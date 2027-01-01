// Donor-free: compare the primitive against the actual pinned scalar
// instruction order, plus an independent source-expression check for finite
// ordinary matrices. Inspect result bits, sticky flags, stores and admission.
#include "xbox/gather_clip4.h"
#ifdef NXDK
#include <windows.h>
#else
#include <stdio.h>
#endif
volatile uint32_t xbox_gather_clip4_receipt[12];
static uint32_t seed=0x7bed481c;
static uint32_t next(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static inline float as_f(uint32_t u){float f;__builtin_memcpy(&f,&u,4);return f;}
static inline uint32_t as_u(float f){uint32_t u;__builtin_memcpy(&u,&f,4);return u;}
static uint32_t read_mx(void){uint32_t u;__asm__ volatile("stmxcsr %0":"=m"(u)::"memory");return u;}
static void write_mx(uint32_t u){__asm__ volatile("ldmxcsr %0"::"m"(u):"memory");}

// Each original COFF row is scalar: (m0*x + m1*y), (m2*z + m3), then
// the latter as destination plus the former. Multiple distinct NaNs make
// multiplication destination and the final addition destination observable.
__attribute__((noinline)) static void baseline(float *out,const float *m,
                                                const float *xyz)
{
    float a,b,c;
    __asm__ volatile("movss %[my],%[b]; mulss %[y],%[b]; "
                     "movss %[mx],%[a]; mulss %[x],%[a]; addss %[b],%[a]; "
                     "movss %[mz],%[c]; mulss %[z],%[c]; addss %[mw],%[c]; addss %[a],%[c]"
                     :[a]"=&x"(a),[b]"=&x"(b),[c]"=&x"(c)
                     :[mx]"m"(m[0]),[my]"m"(m[1]),[mz]"m"(m[2]),[mw]"m"(m[3]),
                      [x]"m"(xyz[0]),[y]"m"(xyz[1]),[z]"m"(xyz[2]));
    *out=c;
}
__attribute__((noinline)) static void finite_source(float *out,const float *m,const float *p)
{
    *out=(p[0]*m[0]+p[1]*m[1])+(p[2]*m[2]+m[3]);
}
static bool check(const float *m,const float xyz[3],uint32_t mx,unsigned shift,bool ordinary)
{
    XboxGatherClip4 plan;
    _Alignas(16) float slab[12];
    float ref[4];
    const unsigned at=1+shift;
    for(unsigned j=0;j<12;j++)slab[j]=as_f(0xbad04400u+j);
    write_mx(mx);
    for(unsigned j=0;j<4;j++)baseline(&ref[j],m+4*j,xyz);
    uint32_t statusA=read_mx()&0x3f;
    write_mx(mx);
    xbox_GatherClip4Prepare(&plan,m);
    xbox_GatherClip4Store(&slab[at],&plan,xyz[0],xyz[1],xyz[2]);
    uint32_t statusB=read_mx()&0x3f;
    ++xbox_gather_clip4_receipt[1];
    if(statusA!=statusB){
        xbox_gather_clip4_receipt[4]=0xf1;
        xbox_gather_clip4_receipt[5]=statusA;xbox_gather_clip4_receipt[6]=statusB;
        return false;
    }
    for(unsigned j=0;j<12;j++){
        uint32_t expected=j<at || j>=at+4?0xbad04400u+j:as_u(ref[j-at]);
        if(as_u(slab[j])!=expected){
            xbox_gather_clip4_receipt[4]=j;
            xbox_gather_clip4_receipt[5]=expected;xbox_gather_clip4_receipt[6]=as_u(slab[j]);
            return false;
        }
    }
    ++xbox_gather_clip4_receipt[2+ordinary];
    if(ordinary){
        for(unsigned j=0;j<4;j++){
            float v;finite_source(&v,m+4*j,xyz);
            if(as_u(v)!=as_u(ref[j])){
                xbox_gather_clip4_receipt[4]=0xc0+j;
                xbox_gather_clip4_receipt[5]=as_u(v);xbox_gather_clip4_receipt[6]=as_u(ref[j]);return false;
            }
        }
    }
    return true;
}
static bool run(uint32_t original)
{
    static const uint32_t special[]={0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,
        0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7f800001,0xff812345,
        0x7fc12345,0xffc12345,0x7fc01a9e,0x7fe552ab,0x3f800000,0xbf800000};
    // Never do arithmetic with exceptions unmasked; ensure the packed guard
    // refuses each unmasked-exception setting and skips tiny vertex batches.
    uint32_t masked=(original|0x1f80u)&~0x3fu;
    write_mx(masked);
    if(xbox_GatherClip4Eligible(0)||xbox_GatherClip4Eligible(3)||!xbox_GatherClip4Eligible(4))return false;
    for(unsigned mask=7;mask<=12;mask++){
        write_mx(masked&~(1u<<mask));bool active=xbox_GatherClip4Eligible(20);write_mx(masked);
        if(active)return false;
    }
    for(unsigned mode=0;mode<8;mode++){
        uint32_t mx=(masked&~0xe000u)|((mode&3)<<13)|((mode>>2)<<15);
        xbox_gather_clip4_receipt[7]=mode;
        for(unsigned n=0;n<1024;n++){
            _Alignas(16) float ms[19];float *m=ms+(n&3);float p[3];
            const bool ordinary=(n&3)==0;
            for(unsigned j=0;j<19;j++){
                uint32_t u;
                if(ordinary)u=(next()&0x807fffffu)|((118u+next()%18u)<<23);
                else if((n&3)==1)u=special[next()%(sizeof special/sizeof *special)];
                else u=next();
                if(j<16)m[j]=as_f(u);else p[j-16]=as_f(u);
            }
            if(!check(m,p,mx,(n>>2)&3,ordinary))return false;
        }
    }
    return true;
}
int main(void)
{
    uint32_t original=read_mx();xbox_gather_clip4_receipt[0]=0x434c5034;
    const bool ok=run(original);write_mx(original);xbox_gather_clip4_receipt[11]=ok?0x50415353:0x4641494c;
#ifdef NXDK
    for(;;)Sleep(1000);
#else
    printf("%s cols=%u special/random=%u ordinary=%u item=%x expected=%08x got=%08x rounding/ftz=%u\n",
           ok?"PASS":"FAIL",xbox_gather_clip4_receipt[1],xbox_gather_clip4_receipt[2],xbox_gather_clip4_receipt[3],xbox_gather_clip4_receipt[4],xbox_gather_clip4_receipt[5],xbox_gather_clip4_receipt[6],xbox_gather_clip4_receipt[7]);
#endif
    return ok?0:1;
}
