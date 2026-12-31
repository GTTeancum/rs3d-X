// Pending title rendering and independent shell presentation at stock memory.
#include <windows.h>
#include <hal/debug.h>
#include "xbox/nv2a_draw.h"
volatile uint32_t xbox_frame_receipt[16];
static void require(bool ok, uint32_t stop)
{
    if(ok)return;
    xbox_frame_receipt[14]=stop;xbox_frame_receipt[15]=0x4641494c;
    for(;;)Sleep(1000);
}
static void sample(const uint32_t *p,uint32_t pitch,unsigned slot,uint32_t expected)
{
    require(p && pitch>=640*4,100+slot);
    uint32_t value=*(const volatile uint32_t*)((const uint8_t*)p+200*pitch+300*4);
    xbox_frame_receipt[slot]=value;
    require(value==expected,200+slot);
}
int main(void)
{
    uint32_t pitch=0;const uint32_t *p;
    xbox_frame_receipt[0]=0x52534652;
    require(xbox_NvInitWithExtra(),1);
    require(!xbox_NvCopyExtraToBack() && !xbox_NvEndExtra(),2);
    require(xbox_NvBeginExtra(0xffff0000),3);
    require(!xbox_NvPresent()&&!xbox_NvCopyExtraToBack(),4);
    p=xbox_NvReadBack(&pitch);sample(p,pitch,1,0xffff0000);
    require(xbox_NvEndExtra(),5);
    p=xbox_NvReadExtra(&pitch);sample(p,pitch,2,0xffff0000);
    require(xbox_NvBegin(0xff0000ff)&&xbox_NvPresent(),6);
    p=xbox_NvReadPresented(&pitch);sample(p,pitch,3,0xff0000ff);
    p=xbox_NvReadExtra(&pitch);sample(p,pitch,4,0xffff0000);
    require(xbox_NvBegin(0xff000000)&&xbox_NvCopyExtraToBack(),7);
    p=xbox_NvReadBack(&pitch);sample(p,pitch,5,0xffff0000);
    require(xbox_NvPresent(),8);
    p=xbox_NvReadPresented(&pitch);sample(p,pitch,6,0xffff0000);
    require(xbox_NvBeginExtra(0xff00ff00)&&xbox_NvEndExtra(),9);
    p=xbox_NvReadExtra(&pitch);sample(p,pitch,7,0xff00ff00);
    p=xbox_NvReadPresented(&pitch);sample(p,pitch,8,0xffff0000);
    require(xbox_NvBegin(0)&&xbox_NvCopyExtraToBack()&&xbox_NvPresent(),10);
    p=xbox_NvReadPresented(&pitch);sample(p,pitch,9,0xff00ff00);
    require(xbox_NvShutdown(),11);
    xbox_frame_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
