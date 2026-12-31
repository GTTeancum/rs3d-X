// Native cyclic buffer test using deterministic, non-musical low-amplitude
// PCM bytes. No game files, music, captured sample output, or synthetic cursor.
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "musyx/types.h"
s32 WINAPI DirectSoundCreate(void *guid,void **out,void *outer);
extern volatile uint32_t xbox_pcm_pattern_bytes,xbox_pcm_pattern_hash,xbox_pcm_pattern_callbacks;
volatile uint32_t xbox_pcm_pattern_receipt[12];
void re_Log(const char *fmt,...){(void)fmt;}
static uint8_t byte(unsigned i)
{
    // Arbitrary low-amplitude signed 16-bit values; not a tune.
    unsigned value=((i/2)*19u+((i/2)>>3)*7u)&127u;
    return i&1?0:(uint8_t)value;
}
static void stop(bool pass,unsigned stage){
    xbox_pcm_pattern_receipt[10]=stage;
    xbox_pcm_pattern_receipt[11]=pass?0x50415353:0x4641494c;
    for(;;)Sleep(1000);
}
#define REQUIRE(x,n) do{if(!(x))stop(false,n);}while(0)
int main(void)
{
    xbox_pcm_pattern_receipt[0]=0x52535050;
    DS_IDirectSound *dev=NULL;
    REQUIRE(DirectSoundCreate(NULL,(void**)&dev,NULL)==0&&dev,1);
    typedef s32(WINAPI *Create)(void*,const DS_BUFFERDESC*,void**,void*);
    DS_WAVEFORMATEX f={1,2,22050,88200,4,16,0};
    const unsigned size=6000;
    DS_BUFFERDESC d={sizeof d,0x14000,size,0,&f};
    DS_IDirectSoundBuffer *buf=NULL;
    REQUIRE(((Create)dev->vtbl->CreateSoundBuffer)(dev,&d,(void**)&buf,NULL)==0&&buf,2);
    typedef s32(WINAPI *Lock)(void*,u32,u32,void**,u32*,void**,u32*,u32);
    typedef s32(WINAPI *Unlock)(void*,void*,u32,void*,u32);
    typedef s32(WINAPI *Play)(void*,u32,u32,u32);
    typedef s32(WINAPI *Position)(void*,u32*,u32*);
    typedef s32(WINAPI *Void)(void*);
    void *a,*b;u32 n,m;
    REQUIRE(((Lock)buf->vtbl->Lock)(buf,0,size,&a,&n,&b,&m,0)==0&&n==size&&m==0,3);
    for(unsigned i=0;i<size;++i)((uint8_t*)a)[i]=byte(i);
    REQUIRE(((Unlock)buf->vtbl->Unlock)(buf,a,n,b,m)==0,4);
    REQUIRE(((Play)buf->vtbl->Play)(buf,0,0,1)==0,5);
    // Wait for the real hardware-driven callback, not elapsed time as a
    // fabricated cursor. The bound also detects a stalled native device.
    for(unsigned i=0;i<500 && xbox_pcm_pattern_bytes<size*2;++i)Sleep(20);
    u32 p,w;
    REQUIRE(((Position)buf->vtbl->GetCurrentPosition)(buf,&p,&w)==0,6);
    xbox_pcm_pattern_receipt[1]=p;
    REQUIRE(((Void)buf->vtbl->Stop)(buf)==0,7);
    uint32_t count=xbox_pcm_pattern_bytes,h=xbox_pcm_pattern_hash;
    xbox_pcm_pattern_receipt[2]=count;xbox_pcm_pattern_receipt[3]=h;
    xbox_pcm_pattern_receipt[4]=xbox_pcm_pattern_callbacks;
    uint32_t expected=2166136261u;
    for(uint32_t i=0;i<count;++i)expected=(expected^byte(i%size))*16777619u;
    xbox_pcm_pattern_receipt[5]=expected;
    REQUIRE(count>=size*2&&count%4==0&&h==expected,8);
    REQUIRE(((Position)buf->vtbl->GetCurrentPosition)(buf,&p,&w)==0&&p==0&&w==0,9);
    REQUIRE(((Void)buf->vtbl->Release)(buf)==0,10);
    REQUIRE(((Void)dev->vtbl->Release)(dev)==1,11);
    stop(true,12);
}
