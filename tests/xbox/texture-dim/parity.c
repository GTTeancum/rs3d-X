// Compare the actual two template bodies and push packets. Only the physical
// provider is mocked; method IDs and SUBCH_3D, count-1 PB header match pbkit.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct {void *memory;uint32_t width,height,pitch;bool swizzled;} XboxNvTexture;
typedef struct {bool clamp_u,clamp_v,linear_filter;} XboxNvState;
enum {NV097_SET_TEXTURE_OFFSET=0x1b00,NV097_SET_TEXTURE_FORMAT=0x1b04,NV097_SET_TEXTURE_ADDRESS=0x1b08,
      NV097_SET_TEXTURE_CONTROL0=0x1b0c,NV097_SET_TEXTURE_CONTROL1=0x1b10,
      NV097_SET_TEXTURE_FILTER=0x1b14,NV097_SET_TEXTURE_IMAGE_RECT=0x1b1c};
static uint32_t physical_base,lookups;static int storage;
static uint32_t physical(const void *p){CHECK(p==&storage);lookups++;return physical_base;}
static uint32_t *pb_push1(uint32_t *p,uint32_t method,uint32_t value)
{*p++=(1u<<18)+method;*p++=value;return p;}
#define log2pow2 slow_exp
#define texture_packet slow_packet
#include "packet.inc"
#undef log2pow2
#undef texture_packet
#define RS3D_NV2A_TEXTURE_DIM_BSR 1
#define log2pow2 fast_exp
#define texture_packet fast_packet
#include "packet.inc"
#undef log2pow2
#undef texture_packet
static unsigned dims,packets,words;
static void dim(uint32_t n)
{
    uint32_t r=slow_exp(n);CHECK(fast_exp(n)==r);
    CHECK(n?((n>>r)==1):!r);dims++;
}
static void pair(const XboxNvTexture *t,const XboxNvState *s)
{
    uint32_t a[26],b[26];for(unsigned i=0;i<26;i++)a[i]=b[i]=0xfade55cc;
    unsigned before=lookups;physical_base+=4096;
    unsigned n=(unsigned)(slow_packet(a,t,s)-a);CHECK(lookups-before==(t!=NULL));
    unsigned m=(unsigned)(fast_packet(b,t,s)-b);CHECK(lookups-before==2u*(t!=NULL));
    CHECK(n==m&&n==(t?(t->swizzled?16u:20u):8u)&&!memcmp(a,b,sizeof a));
    if(t){
        CHECK(a[0]==((1u<<18)+NV097_SET_TEXTURE_OFFSET)&&a[1]==physical_base);
        CHECK(a[2]==((1u<<18)+NV097_SET_TEXTURE_FORMAT));
        uint32_t fmt=t->swizzled?(0x1062au|(slow_exp(t->width)<<20)|(slow_exp(t->height)<<24)):0x1122au;
        CHECK(a[3]==fmt);
    }
    packets++;words+=n;
}
int main(void)
{
    for(uint32_t n=0;n<=UINT16_MAX;n++)dim(n);
    for(unsigned i=0;i<32;i++){uint32_t k=1u<<i;dim(k-1);dim(k);dim(k+1);}
    uint32_t seed=0x8e123abcu;
    for(unsigned i=0;i<65536;i++){seed=seed*1664525u+1013904223u;dim(seed);}
    dim(UINT32_MAX);dim(UINT32_MAX-1);dim(0x7ffffffe);
    uint32_t values[]={0,1,2,3,4,7,8,15,16,17,31,32,63,64,65,127,128,255,256,
        511,512,640,959,1023,1024,1025,65535,0x40000000,0x7fffffff,0x80000000,UINT32_MAX};
    for(unsigned si=0;si<8;si++){
        XboxNvState s={si&1,si&2,si&4};pair(NULL,&s);
        for(unsigned w=0;w<sizeof values/sizeof values[0];w++)for(unsigned h=0;h<sizeof values/sizeof values[0];h++)
            for(unsigned sw=0;sw<2;sw++){
                XboxNvTexture t={&storage,values[w],values[h],values[w]*4u+64u,sw!=0};pair(&t,&s);
            }
    }
    printf("%u integer dimensions; %u texture packet cases, all %u dwords/order and %u physical lookups exact.\n",dims,packets,words,lookups);
}
