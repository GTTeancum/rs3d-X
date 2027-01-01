// Donor-free bit/canary differential. No graphics payload, device or float
// conversion; exercise every binary32/packed-color bit as opaque bytes.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "xbox/gather_tl_carry.h"
#ifdef NXDK
#include <windows.h>
#else
#include <stdio.h>
#endif
volatile uint32_t xbox_gather_tl_carry_receipt[12];
static uint32_t seed=0x1f42b103;
static uint32_t next(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static bool check(unsigned shift,uint8_t textured,uint8_t gouraud)
{
    _Alignas(16) uint32_t raw[12],out[20],source_copy[12],ref[20],before[20];const unsigned sa=shift&3,da=4+((shift>>2)&3);
    uint32_t *s=raw+sa,*d=out+da,*r=ref+da;
    for(unsigned i=0;i<12;i++)raw[i]=next();
    for(unsigned i=0;i<20;i++)out[i]=next();
    memcpy(source_copy,raw,sizeof raw);memcpy(ref,out,sizeof out);memcpy(before,out,sizeof out);
    // Reference is the original full-32-byte vertex assignment.
    memcpy(r,s,32);
    xbox_GatherTLCarry(d,s,textured,gouraud);
    for(unsigned i=0;i<20;++i) {
        unsigned w=i-da;
        bool kept=w==5 || (w==4 && gouraud) || ((w==6 || w==7) && !textured);
        if(out[i]!=(kept?s[w]:before[i])){xbox_gather_tl_carry_receipt[4]=i+1;return false;}
    }
    // Downstream canonical assignments are unchanged in both variants.
    for(unsigned i=0;i<4;i++)d[i]=r[i]=next();
    if(textured){d[6]=r[6]=next();d[7]=r[7]=next();}
    if(!gouraud)d[4]=r[4]=next();
    ++xbox_gather_tl_carry_receipt[1];
    ++xbox_gather_tl_carry_receipt[6+((textured!=0)*2+(gouraud!=0))];
    if(memcmp(raw,source_copy,sizeof raw)||memcmp(ref,out,sizeof out))return false;
    return true;
}
int main(void)
{
    static const uint8_t item[]={0,1,2,255};
    xbox_gather_tl_carry_receipt[0]=0x544c4359;
    bool ok=true;
    for(unsigned b=0;b<32 && ok;b++)for(unsigned a=0;a<16 && ok;a++)
      for(unsigned t=0;t<4 && ok;t++)for(unsigned g=0;g<4 && ok;g++)ok=check(a,item[t],item[g]);
    xbox_gather_tl_carry_receipt[11]=ok?0x50415353:0x4641494c;
#ifdef NXDK
    for(;;)Sleep(1000);
#else
    printf("%s corners=%u flag cases=%u/%u/%u/%u first-bad-slot=%u\n",ok?"PASS":"FAIL",xbox_gather_tl_carry_receipt[1],xbox_gather_tl_carry_receipt[6],xbox_gather_tl_carry_receipt[7],xbox_gather_tl_carry_receipt[8],xbox_gather_tl_carry_receipt[9],xbox_gather_tl_carry_receipt[4]);
#endif
    return ok?0:1;
}
