// Donor-free exact 32-byte copy with all byte offsets, overlap directions,
// arbitrary bit patterns, guards and the actual 36-byte queue stride.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "xbox/gather_tl_copy.h"
#ifdef NXDK
#include <windows.h>
#else
#include <stdio.h>
#endif
volatile uint32_t xbox_gather_wide_receipt[12];
static uint32_t seed=0x51e27893;
static uint32_t next(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static bool one(unsigned src,unsigned dst)
{
    _Alignas(16) uint8_t ref[224],actual[224],snap[32];
    for(unsigned i=0;i<sizeof actual;i+=4){uint32_t u=next();__builtin_memcpy(actual+i,&u,4);}
    memcpy(ref,actual,sizeof ref);
    for(unsigned i=0;i<32;i++)snap[i]=ref[src+i];
    for(unsigned i=0;i<32;i++)ref[dst+i]=snap[i];
    xbox_GatherCopyTL32(actual+dst,actual+src);++xbox_gather_wide_receipt[1];
    if(src==dst)++xbox_gather_wide_receipt[2];
    else if(src<dst+32 && dst<src+32)++xbox_gather_wide_receipt[3];
    else ++xbox_gather_wide_receipt[4];
    if(!memcmp(actual,ref,sizeof ref))return true;
    xbox_gather_wide_receipt[5]=src;xbox_gather_wide_receipt[6]=dst;return false;
}
int main(void)
{
    xbox_gather_wide_receipt[0]=0x57494445;
    bool ok=true;
    for(unsigned s=0;s<64&&ok;s++)for(unsigned d=0;d<64&&ok;d++)ok=one(s,d);
    for(unsigned s=0;s<32&&ok;s++)for(unsigned d=0;d<4&&ok;d++)ok=one(s,72+36*d);
    xbox_gather_wide_receipt[11]=ok?0x50415353:0x4641494c;
#ifdef NXDK
    for(;;)Sleep(1000);
#else
    printf("%s pairs=%u identical=%u overlapping=%u disjoint=%u at=%u/%u\n",ok?"PASS":"FAIL",xbox_gather_wide_receipt[1],xbox_gather_wide_receipt[2],xbox_gather_wide_receipt[3],xbox_gather_wide_receipt[4],xbox_gather_wide_receipt[5],xbox_gather_wide_receipt[6]);
#endif
    return ok?0:1;
}
