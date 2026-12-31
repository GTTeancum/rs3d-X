// Native binary32 clamp and quantization parity; no title data.
#include <windows.h>
#include "xbox/float_bits.h"
volatile uint32_t xbox_float_clamp_receipt[12];
static uint32_t rng=0x6a9c88f2;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint32_t bits(float f){uint32_t v;memcpy(&v,&f,4);return v;}
static bool check(uint32_t input)
{
    float f;memcpy(&f,&input,4);
    unsigned a=(unsigned)floorf(fminf(255.0f,fmaxf(0.0f,f))+0.5f),b=xbox_QuantizeByte(f);
    ++xbox_float_clamp_receipt[1];
    if(a!=b){
        xbox_float_clamp_receipt[3]=input;
        xbox_float_clamp_receipt[4]=a;xbox_float_clamp_receipt[5]=b;
        return false;
    }
    if(isfinite(f)){
        const float hi[]={1,480,640};
        for(unsigned i=0;i<3;++i){
            uint32_t old=bits(fminf(hi[i],fmaxf(0.0f,f))),now=bits(xbox_ClampFinite(f,hi[i]));
            ++xbox_float_clamp_receipt[2];
            if(old!=now){xbox_float_clamp_receipt[3]=input;xbox_float_clamp_receipt[4]=old;xbox_float_clamp_receipt[5]=now;return false;}
        }
    }
    return true;
}
static void stop(bool pass,uint16_t saved){
    __asm__ volatile("fldcw %0"::"m"(saved));
    xbox_float_clamp_receipt[11]=pass?0x50415353:0x4641494c;
    for(;;)Sleep(1000);
}
int main(void)
{
    xbox_float_clamp_receipt[0]=0x52534643;
    uint16_t saved;
    __asm__ volatile("fnstcw %0":"=m"(saved));
    static const uint32_t mant[]={0,1,0x3fffff,0x400000,0x400001,0x7fffff};
    for(unsigned mode=0;mode<4;++mode){
        uint16_t control=(saved&~0xc00u)|(mode<<10);
        __asm__ volatile("fldcw %0"::"m"(control));
        xbox_float_clamp_receipt[6]=mode;
        for(unsigned sign=0;sign<2;++sign)
          for(unsigned exp=0;exp<256;++exp)
            for(unsigned m=0;m<sizeof mant/sizeof mant[0];++m)
                if(!check((sign<<31)|(exp<<23)|mant[m]))stop(false,saved);
        for(unsigned i=0;i<256;++i){
            float f=i+0.5f;uint32_t w=bits(f);
            for(int delta=-2;delta<=2;++delta)if(!check(w+delta))stop(false,saved);
        }
        for(unsigned i=0;i<100000;++i)if(!check(next()))stop(false,saved);
    }
    stop(true,saved);
}
