// Ordinary host cc -std=c11 -I src tests/xbox/final_show_blit_state_test.c.
// No emulated GPU or donor data. Keep the independent expected raw words explicit.
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "xbox/final_show_blit.h"
enum {SUBCH_4=4,SUBCH_3=3,DMA_CHANNEL_3D_3=3,DMA_CHANNEL_BITBLT_IMAGES=11,
      NV10_CONTEXT_SURFACES_2D_SET_DMA_IN_MEMORY0=0x184,NV10_CONTEXT_SURFACES_2D_FORMAT=0x300,
      NV_IMAGE_BLIT_COLOR_KEY=0x184,NV_IMAGE_BLIT_OPERATION=0x2fc};
static uint32_t words[25],*next;
static unsigned groups;
static void pb_push_to(unsigned sub,uint32_t *p,unsigned method,unsigned n)
{
    assert(p==next && p>=&words[2] && p+n<&words[23] && n && n<=7);
    assert(sub==3 || sub==4);
    *p=(uint32_t)((n<<18)+(sub<<13)+method);
    next+=n+1;++groups;
}
#include "xbox/final_show_packet.h"
static void packet(unsigned src)
{
    for(unsigned i=0;i<25;++i)words[i]=0xd14b5421;
    next=words+2;groups=0;
    uint32_t *end=xbox_FinalBlitPacket(next,src);
    const uint32_t expected[]={
        0x88184,3,11,
        0x108300,0x0a,0x0a000a00,src,0,
        0x1c6184,18,18,18,18,18,18,17,
        0x1062fc,3,0,0,0x01e00280};
    assert(sizeof expected/sizeof *expected==21 && groups==4 && end==words+23 && next==end);
    assert(memcmp(expected,words+2,sizeof expected)==0);
    assert(words[0]==0xd14b5421 && words[1]==0xd14b5421 &&
           words[23]==0xd14b5421 && words[24]==0xd14b5421);
}
static bool model(unsigned w,unsigned h,unsigned p,unsigned fmt,uint32_t a,uint32_t b)
{
    uint64_t ae=(uint64_t)a+(uint64_t)p*h,be=(uint64_t)b+(uint64_t)p*h;
    return w==640 && h==480 && p==2560 && fmt==8 &&
           a && b && a%16384u==0 && b%16384u==0 &&
           ae<=0x03ffb000ull && be<=0x03ffb000ull &&
           (ae<=b || be<=a);
}
int main(void)
{
    unsigned cases=0,yes=0,pk=0;
    const unsigned adr[]={0,1,0x3fff,0x4000,0x8000,0x12bfff,0x12c000,0x12ffff,0x130000,
                          0x0100000,0x0228000,0x022c000,0x0230000,0x03800000,0x03ec8000,
                          0x03ecc000,0x03ed0000,0x03ed4000,0x03ff8000,0x03ffafff,0x04000000,
                          0xffffc000,0xffffffff};
    const unsigned cfg[][4]={{640,480,2560,8},{0,480,2560,8},{639,480,2560,8},{641,480,2560,8},
        {640,0,2560,8},{640,479,2560,8},{640,481,2560,8},{640,480,0,8},
        {640,480,2496,8},{640,480,2624,8},{640,480,2560,7},{640,480,2560,10},
        {0xffffffff,0xffffffff,0xffffffff,8}};
    for(unsigned i=0;i<sizeof adr/sizeof *adr;++i){
        if(xbox_FinalBlitRange(adr[i])){packet(adr[i]);++pk;}
        for(unsigned j=0;j<sizeof adr/sizeof *adr;++j)for(unsigned k=0;k<sizeof cfg/sizeof *cfg;++k){
            const unsigned *c=cfg[k];
            bool can=xbox_FinalBlitQualified(c[0],c[1],c[2],c[3],adr[i],adr[j]);
            assert(can==model(c[0],c[1],c[2],c[3],adr[i],adr[j]));++cases;yes+=can;
        }
    }
    // Aperture limit is not 16K-aligned. Prove the last valid aligned
    // frame vs the immediately next 16K base independently of the fixed table.
    uint32_t final=(0x03ffb000u-0x12c000u)&~0x3fffu;
    assert(xbox_FinalBlitQualified(640,480,2560,8,0x4000u,final));
    assert(!xbox_FinalBlitQualified(640,480,2560,8,0x4000u,final+0x4000u));
    // Adjacent ranges both orders are legal; a single 16K tile of overlap is not.
    const uint32_t a=0x240000u,b=a+0x12c000u;
    assert(xbox_FinalBlitQualified(640,480,2560,8,a,b) && xbox_FinalBlitQualified(640,480,2560,8,b,a));
    assert(!xbox_FinalBlitQualified(640,480,2560,8,a,b-0x4000u));
    assert(yes && yes<cases && pk);
    printf("PASS %u stock-contract comparisons (%u accepted), %u full 21-word packet and guard pairs\n",cases,yes,pk);
}
