// Donor-free parity for clip sign and four independently rounded terrain bytes.
#include "xbox/gather_math.h"
#ifdef NXDK
#include <windows.h>
long __cdecl xbox_lrintf(float);
#else
#include <stdio.h>
#endif

volatile uint32_t xbox_gather_math_receipt[12];
static uint32_t seed=0x9853cdf1;
static uint32_t next(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static float from_bits(uint32_t u){float f;__builtin_memcpy(&f,&u,4);return f;}
static uint16_t read_cw(void){uint16_t w;__asm__ volatile("fnstcw %0":"=m"(w));return w;}
static void write_cw(uint16_t w){__asm__ volatile("fldcw %0"::"m"(w):"memory");}
static uint16_t flags_and_top(void){uint16_t w;__asm__ volatile("fnstsw %0":"=a"(w));return w&0x383f;}
static void clear_flags(void){__asm__ volatile("fnclex":::"memory");}
static uint32_t read_mxcsr(void){uint32_t m;__asm__ volatile("stmxcsr %0":"=m"(m));return m;}
static void write_mxcsr(uint32_t m){__asm__ volatile("ldmxcsr %0"::"m"(m):"memory");}

__attribute__((noinline)) static bool reference_sign(const float *p)
{
#ifdef NXDK
    return signbit(*p)!=0; // Call the pinned PDCLib.
#else
    // Host's signbit may just read a bit; model the actual pinned target FXAM.
    unsigned short sw;
    __asm__ volatile("flds %1; fxam; fstsw %%ax; fstp %%st(0)":"=a"(sw):"m"(*p):"st");
    return (sw&0x200)!=0;
#endif
}
__attribute__((noinline)) static uint8_t reference_byte(const float *p)
{
#ifdef NXDK
    return (uint8_t)xbox_lrintf(*p); // same public i386 assembly as retail path
#else
    int32_t v;
    __asm__ volatile("flds %1; fistpl %0":"=m"(v):"m"(*p):"st","memory");
    return (uint8_t)v;
#endif
}
static bool check_sign(uint32_t bits)
{
    const float f=from_bits(bits);
    bool a=reference_sign(&f),b=xbox_GatherNegativeZ(&f);
    ++xbox_gather_math_receipt[1];
    if(a==b)return true;
    xbox_gather_math_receipt[4]=bits;
    xbox_gather_math_receipt[5]=a;
    xbox_gather_math_receipt[6]=b;
    return false;
}
static bool check_color(const float in[4])
{
    struct {uint32_t pre;uint8_t dst[4];uint32_t post;} result={0x12345678,{0},0xa9876543};
    uint8_t ref[4]={0};
    clear_flags();
    ref[3]=reference_byte(&in[3]); ref[0]=reference_byte(&in[2]);
    ref[1]=reference_byte(&in[1]); ref[2]=reference_byte(&in[0]);
    uint16_t expected_flags=flags_and_top();
    clear_flags();
    xbox_GatherTerrainColor(result.dst,in);
    uint16_t actual_flags=flags_and_top();
    uint32_t a,b;
    __builtin_memcpy(&a,ref,4);
    __builtin_memcpy(&b,result.dst,4);
    ++xbox_gather_math_receipt[2];
    if(a==b && expected_flags==actual_flags && result.pre==0x12345678 && result.post==0xa9876543)return true;
    xbox_gather_math_receipt[4]=xbox_gather_math_receipt[2];
    xbox_gather_math_receipt[5]=a; xbox_gather_math_receipt[6]=b;
    xbox_gather_math_receipt[7]=expected_flags;xbox_gather_math_receipt[8]=actual_flags;
    return false;
}
static bool run(void)
{
    static const uint32_t mant[]={0,1,2,0x3fffff,0x400000,0x400001,0x7ffffe,0x7fffff};
    static const uint32_t special[]={0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,
        0x7f800000,0xff800000,0x7f800001,0xff800001,0x7fc12345,0xffc12345,
        0x4effffff,0x4f000000,0xcf000000,0xcf000001,0x3f000000,0xbf000000,0x437f8000,0xc37f8000};
    for(unsigned sign=0;sign<2;++sign)
        for(unsigned exp=0;exp<256;++exp)
            for(unsigned i=0;i<sizeof mant/sizeof *mant;++i)
                if(!check_sign((sign<<31)|(exp<<23)|mant[i]))return false;
    for(unsigned i=0;i<8192;++i)if(!check_sign(next()))return false;
    for(unsigned rounding=0;rounding<4;++rounding){
        clear_flags();
        write_cw((read_cw()&~(3u<<10))|0x3fu|(rounding<<10));
        // Deliberately disagree with x87, while masking SSE exceptions.
        write_mxcsr((read_mxcsr()&~(3u<<13))|0x1f80u|(((rounding+1)&3)<<13));
        xbox_gather_math_receipt[3]=rounding;
        for(int k=-257;k<=512;k++){
            float in[]={k+0.5f,k-0.5f,k+0.25f,k-0.75f};
            if(!check_color(in))return false;
        }
        for(unsigned i=0;i<sizeof special/sizeof *special;i++) {
            float in[4];
            for(unsigned j=0;j<4;j++)in[j]=from_bits(special[(i+j)%(sizeof special/sizeof *special)]);
            if(!check_color(in))return false;
        }
        for(unsigned i=0;i<3072;i++){
            float in[4];
            for(unsigned j=0;j<4;j++)in[j]=from_bits(next());
            if(!check_color(in))return false;
        }
    }
    return true;
}
int main(void)
{
    const uint16_t cw=read_cw();const uint32_t mxcsr=read_mxcsr();
    write_cw(cw|0x3f);write_mxcsr(mxcsr|0x1f80u);
    xbox_gather_math_receipt[0]=0x47544852;
    bool ok=run();
    clear_flags();write_cw(cw);write_mxcsr(mxcsr);
    xbox_gather_math_receipt[11]=ok?0x50415353:0x4641494c;
#ifdef NXDK
    for(;;)Sleep(1000);
#else
    printf("%s signs=%u colors=%u mode=%u fail=%08x expected=%08x actual=%08x x87=%x/%x\n",ok?"PASS":"FAIL",xbox_gather_math_receipt[1],xbox_gather_math_receipt[2],xbox_gather_math_receipt[3],xbox_gather_math_receipt[4],xbox_gather_math_receipt[5],xbox_gather_math_receipt[6],xbox_gather_math_receipt[7],xbox_gather_math_receipt[8]);
#endif
    return ok?0:1;
}
