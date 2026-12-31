// Actual target comparison with its pinned PDCLib classifier. No title data.
#include <windows.h>
#include "xbox/float_bits.h"
volatile uint32_t xbox_float_bits_receipt[8];
static uint32_t seed=0x65f0c392;
static uint32_t next(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static bool check(uint32_t bits)
{
    float f;
    memcpy(&f,&bits,4);
    bool a=isfinite(f),b=xbox_Finite32(f);
    ++xbox_float_bits_receipt[1];
    if(a==b)return true;
    xbox_float_bits_receipt[2]=bits;
    xbox_float_bits_receipt[3]=a;
    xbox_float_bits_receipt[4]=b;
    return false;
}
static void stop(bool pass){xbox_float_bits_receipt[7]=pass?0x50415353:0x4641494c;for(;;)Sleep(1000);}
int main(void)
{
    xbox_float_bits_receipt[0]=0x52534642;
    static const uint32_t mant[]={0,1,2,0x3fffff,0x400000,0x400001,0x7ffffe,0x7fffff};
    for(unsigned sign=0;sign<2;++sign)
      for(unsigned exp=0;exp<256;++exp)
        for(unsigned m=0;m<sizeof mant/sizeof mant[0];++m)
            if(!check((sign<<31)|(exp<<23)|mant[m]))stop(false);
    for(unsigned i=0;i<1000000;++i)if(!check(next()))stop(false);
    stop(true);
}
