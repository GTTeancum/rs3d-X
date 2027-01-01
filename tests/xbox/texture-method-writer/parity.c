// Donor-free. Compare the original wrappers and optional texture-only adapter
// through the same actual pinned pbkit method writer, in debug and release.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef uint32_t DWORD;
typedef struct {void *memory;uint32_t width,height,pitch;bool swizzled;} XboxNvTexture;
typedef struct {bool clamp_u,clamp_v,linear_filter;} XboxNvState;
enum {NV097_SET_TEXTURE_OFFSET=0x1b00,NV097_SET_TEXTURE_FORMAT=0x1b04,NV097_SET_TEXTURE_ADDRESS=0x1b08,
      NV097_SET_TEXTURE_CONTROL0=0x1b0c,NV097_SET_TEXTURE_CONTROL1=0x1b10,
      NV097_SET_TEXTURE_FILTER=0x1b14,NV097_SET_TEXTURE_IMAGE_RECT=0x1b1c};
#include "sdk-constants.inc"
enum {WRONG_CURSOR=1,NO_BEGIN,TOO_BIG,PHYSICAL=1,METHOD};
typedef struct {uint32_t kind,offset,sub,method,count;} Event;
typedef struct {
    uint32_t words[64],nevents,header_calls,wrap1,wrap_to,result,error,index,next;
    Event events[16];
} Run;
static Run *active;
static uint32_t *pb_PushNext,pb_PushIndex,pb_BeginEndPair,bus;
static int storage;
static jmp_buf escape;
static void debugPrint(const char *msg)
{
    if(strstr(msg,"new write address"))active->error=WRONG_CURSOR;
    else if(strstr(msg,"missing pb_begin"))active->error=NO_BEGIN;
    else if(strstr(msg,"exceed 128"))active->error=TOO_BIG;
    else CHECK(!"unexpected pinned pbkit diagnostic");
}
#define assert(e) do{if(!(e)){CHECK(active->error);longjmp(escape,1);}}while(0)
#define pb_push_to pinned_validator
#include "sdk-validator.inc"
#undef pb_push_to
// Count/trace actual validation attempts (including those that fail).
static void pb_push_to(DWORD sub,uint32_t *p,DWORD command,DWORD n)
{
    CHECK(active->nevents<16);
    active->events[active->nevents++]=(Event){METHOD,(uint32_t)(p-active->words),sub,command,n};
    active->header_calls++;
    pinned_validator(sub,p,command,n);
}
#define pb_push1_to pinned_wrapper_to
#include "pb_push1_to.inc"
#undef pb_push1_to
static uint32_t *pb_push1_to(DWORD sub,uint32_t *p,DWORD m,DWORD v)
{active->wrap_to++;return pinned_wrapper_to(sub,p,m,v);}
#define pb_push1 pinned_wrapper1
#include "pb_push1.inc"
#undef pb_push1
static uint32_t *pb_push1(uint32_t *p,DWORD m,DWORD v)
{active->wrap1++;return pinned_wrapper1(p,m,v);}
static uint32_t physical(const void *p)
{
    CHECK(p==&storage&&active->nevents==0);
    active->events[active->nevents++]=(Event){PHYSICAL,0,0,0,bus};return bus;
}
#define texture_packet control_packet
#define log2pow2 control_log
#include "texture-packet.inc"
#undef texture_packet
#undef log2pow2
#define RS3D_NV2A_TEXTURE_PUSH_DIRECT 1
#define texture_packet candidate_packet
#define log2pow2 candidate_log
#include "texture-packet.inc"
#undef texture_packet
#undef log2pow2
static void run(Run *r,bool direct,const XboxNvTexture *t,const XboxNvState *s,unsigned offset,unsigned seed,unsigned fault)
{
    memset(r,0,sizeof *r);
    for(unsigned i=0;i<64;i++)r->words[i]=0xfeed0000u+i;
    r->result=UINT32_MAX;active=r;
    pb_PushNext=r->words+offset+((fault==3||fault==5)?1:0);
    pb_PushIndex=seed;pb_BeginEndPair=fault!=4&&fault!=5;
    if(!setjmp(escape)){
        uint32_t *end=direct?candidate_packet(r->words+offset,t,s):control_packet(r->words+offset,t,s);
        r->result=(uint32_t)(end-r->words);
    }
    r->index=pb_PushIndex;r->next=(uint32_t)(pb_PushNext-r->words);
}
static unsigned msb(uint32_t n){unsigned k=0;while(n>1){k++;n>>=1;}return k;}
static unsigned expected(uint32_t words[20],const XboxNvTexture *t,const XboxNvState *s)
{
    unsigned n=0;
#define WORD(m,v) do{words[n++]=(1u<<18)+(m);words[n++]=(v);}while(0)
    if(t){
        WORD(NV097_SET_TEXTURE_OFFSET,bus);
        WORD(NV097_SET_TEXTURE_FORMAT,t->swizzled?(0x1062au|(msb(t->width)<<20)|(msb(t->height)<<24)):0x1122au);
        if(!t->swizzled){WORD(NV097_SET_TEXTURE_CONTROL1,t->pitch<<16);WORD(NV097_SET_TEXTURE_IMAGE_RECT,(t->width<<16)|t->height);}
        WORD(NV097_SET_TEXTURE_ADDRESS,0x30000u|(s->clamp_v?3u<<8:1u<<8)|(s->clamp_u?3u:1u));
        WORD(NV097_SET_TEXTURE_CONTROL0,0x4003ffc0u);
        WORD(NV097_SET_TEXTURE_FILTER,s->linear_filter?0x02022000u:0x01012000u);
    }else{WORD(NV097_SET_TEXTURE_CONTROL0,0x0003ffc0u);}
    for(unsigned i=1;i<4;i++)WORD(NV097_SET_TEXTURE_CONTROL0+i*0x40u,0x0003ffc0u);
#undef WORD
    return n;
}
static unsigned cases,methods,faults,words,wrapper_calls_avoided;
static void compare(const XboxNvTexture *t,const XboxNvState *s,unsigned offset,unsigned fault)
{
    Run a,b;uint32_t target[20];unsigned n=expected(target,t,s);CHECK(8<=n&&n<=20);
    unsigned seed=fault==1?128u-n:fault==2?129u-n:fault==6?128u:6u;
    run(&a,false,t,s,offset,seed,fault);run(&b,true,t,s,offset,seed,fault);
    CHECK(!memcmp(a.words,b.words,sizeof a.words)&&!memcmp(a.events,b.events,sizeof a.events));
    CHECK(a.nevents==b.nevents&&a.header_calls==b.header_calls&&a.wrap1==a.header_calls&&a.wrap_to==a.header_calls);
    CHECK(!b.wrap1&&!b.wrap_to&&a.result==b.result&&a.error==b.error&&a.index==b.index&&a.next==b.next);
    unsigned error=0;
#ifdef DBG
    error=fault==2||fault==6?TOO_BIG:fault==3||fault==5?WRONG_CURSOR:fault==4?NO_BEGIN:0;
#endif
    CHECK(a.error==error);
    unsigned completed=error?(error==TOO_BIG?a.header_calls-1:0):a.header_calls;
    CHECK(completed<=n/2u);
    for(unsigned i=0;i<64;i++)CHECK(a.words[i]==(i>=offset&&i<offset+2*completed?target[i-offset]:0xfeed0000u+i));
    if(error){CHECK(a.result==UINT32_MAX);faults++;}
    else{CHECK(a.result==offset+n&&a.header_calls==n/2);words+=n;}
#ifdef DBG
    if(!error)CHECK(a.index==seed+n&&a.next==offset+n);
    else if(error==TOO_BIG)CHECK(a.index>128&&a.next==offset+2u*a.header_calls);
    else CHECK(a.index==seed&&a.next==offset+((fault==3||fault==5)?1u:0u));
#else
    CHECK(a.index==seed&&a.next==offset+((fault==3||fault==5)?1u:0u));
#endif
    CHECK(a.nevents==(t!=NULL)+a.header_calls);
    for(unsigned j=0;j<a.header_calls;j++){
        const Event e=a.events[j+(t!=NULL)];
        CHECK(e.kind==METHOD&&e.offset==offset+2*j&&e.sub==SUBCH_3D&&e.count==1&&e.method+(1u<<18)==target[j*2]);
    }
    methods+=a.header_calls;wrapper_calls_avoided+=a.wrap1+a.wrap_to;cases++;
}
int main(void)
{
    uint32_t dim[]={0,1,2,3,4,7,8,15,16,17,31,32,63,64,127,128,255,256,511,512,640,1023,1024,0x80000000u,UINT32_MAX};
    const unsigned size=sizeof dim/sizeof dim[0];
    for(unsigned si=0;si<8;si++)for(unsigned d=0;d<size;d++)for(unsigned type=0;type<3;type++){
        XboxNvState s={si&1,si&2,si&4};
        XboxNvTexture t={&storage,dim[d],dim[(5*d+3)%size],d*65539u,type==2};
        bus=(d==0?0:d==size-1?UINT32_MAX:0x1000u*d+0x34u);
        for(unsigned offset=1;offset<=5;offset+=2)for(unsigned fault=0;fault<7;fault++)compare(type?&t:NULL,&s,offset,fault);
    }
#ifdef DBG
    CHECK(faults!=0);
#else
    CHECK(faults==0);
#endif
    printf("%u packets; %u identical actual validator attempts, %u committed words; %u matched debug stops; %u original wrapper calls bypassed.\n",cases,methods,words,faults,wrapper_calls_avoided);
}
