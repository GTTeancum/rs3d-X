// Donor-free raw 88-byte key oracle. Actual generic routine and production
// fixed routine stay in separate noinline calls. No game data/graphics.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "xbox/draw_key_equal88.h"
#ifdef RS3D_KEY88_HOST
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#else
#include <windows.h>
#include <memoryapi.h>
#endif
#ifndef RS3D_KEY88_SSE1
#error This target oracle must test the real SSE1 fixed-extent branch.
#endif
#define NOINLINE __attribute__((noinline))
volatile uint32_t xbox_draw_key88_receipt[17];
static NOINLINE bool original(const void* a,const void* b){return xbox_DrawKeyEqual(a,b,88);}
static NOINLINE bool active(const void* a,const void* b){return xbox_DrawKeyEqual88(a,b);}
static NOINLINE bool both(const void* a,const void* b,bool answer){
    bool a1=active(a,b),a2=original(a,b),b1=active(b,a),b2=original(b,a);
    return a1==answer&&a2==answer&&b1==answer&&b2==answer;
}
static uint32_t rng=0x5932e841u;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint32_t rdmx(void){uint32_t x;__asm__ volatile("stmxcsr %0":"=m"(x)::"memory");return x;}
static void wrmx(uint32_t x){__asm__ volatile("ldmxcsr %0"::"m"(x):"memory");}
static uint16_t rdsw(void){uint16_t x;__asm__ volatile("fnstsw %0":"=am"(x)::"memory");return x;}
static uint16_t rdcw(void){uint16_t x;__asm__ volatile("fnstcw %0":"=m"(x)::"memory");return x;}
static uint32_t allowed(void){
    struct {unsigned char b[512];} __attribute__((aligned(16))) f;uint32_t mask;
    __asm__ volatile("fxsave %0":"=m"(f)::"memory");memcpy(&mask,f.b+28,4);return mask?mask:0xffbf;
}
static void pattern(unsigned char* p) {
    static const uint32_t special[]={0,0x80000000u,1,0x807fffffu,0x7f800000u,0xff800000u,
        0x7f800001u,0xff812345u,0x7fcdefacu,0xffc43210u,0x7f7fffffu,0x01010101u};
    for(unsigned i=0;i<22;++i){uint32_t u=i<12?special[i]:next();memcpy(p+4*i,&u,4);}
}
static int guard_pages(void){
#ifdef RS3D_KEY88_HOST
    long page=sysconf(_SC_PAGESIZE);if(page<256)return 40;
#else
    const unsigned page=PAGE_SIZE;
#endif
    unsigned char* maps[2];for(unsigned i=0;i<2;++i){
#ifdef RS3D_KEY88_HOST
        maps[i]=mmap(NULL,(size_t)page*3,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(maps[i]==MAP_FAILED||mprotect(maps[i]+page,(size_t)page,PROT_READ|PROT_WRITE))return 41;
#else
        // Only our own six newly allocated user pages. Query back all actual
        // guest page protections before relying on either guard.
        maps[i]=VirtualAlloc(NULL,page*3,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        DWORD old;MEMORY_BASIC_INFORMATION info;
        if(!maps[i]||!VirtualProtect(maps[i],page,PAGE_NOACCESS,&old)||
           !VirtualProtect(maps[i]+2*page,page,PAGE_NOACCESS,&old))return 47;
        for(unsigned j=0;j<3;++j){
            if(!VirtualQuery(maps[i]+j*page,&info,sizeof info)||info.State!=MEM_COMMIT||
               info.Protect!=(j==1?PAGE_READWRITE:PAGE_NOACCESS))return 48;
        }
#endif
    }
    // Entire live extent bracketed by a no-access page on either side.
    for(unsigned side=0;side<4;++side){
        xbox_draw_key88_receipt[15]=0x880000u+side;   // pending only, final success clears it
        unsigned char* a=maps[0]+page+(side&1?page-88:0);
        unsigned char* b=maps[1]+page+(side&2?page-88:0);
        pattern(a);memcpy(b,a,88);if(!both(a,b,true))return 42;
        for(unsigned j=0;j<88;++j){b[j]^=0xff;if(!both(a,b,false))return 43;b[j]^=0xff;}
        ++xbox_draw_key88_receipt[12];
    }
    // Stronger than the valid-object contract: after the first unequal group,
    // even the suffix inside the declared length may be inaccessible. Both
    // implementations must stop exactly at 16/32/48/64/80/84 as before.
    static const unsigned ends[]={16,32,48,64,80,84,88};
    for(unsigned k=0;k<sizeof ends/sizeof *ends;++k){
        xbox_draw_key88_receipt[15]=0x881000u+k;
        unsigned n=ends[k];unsigned char* a=maps[0]+page*2-n,*b=maps[1]+page*2-n;
        for(unsigned j=0;j<n;++j)a[j]=b[j]=(unsigned char)(j*19u+k);
        b[n-1]^=0x81;if(!both(a,b,false))return 44;++xbox_draw_key88_receipt[13];
    }
    // General-function zero length must never become a fixed-extent load.
    if(!xbox_DrawKeyEqual(maps[0],maps[1],0))return 45;
    for(unsigned i=0;i<2;++i){
#ifdef RS3D_KEY88_HOST
        if(munmap(maps[i],(size_t)page*3))return 49;
#else
        if(!VirtualFree(maps[i],0,MEM_RELEASE))return 50;
#endif
    }
    return 0;
}
static int verify(void){
    volatile uint32_t* r=xbox_draw_key88_receipt;
    unsigned char aa[128],bb[128],savedA[128],savedB[128];
    for(unsigned i=0;i<16;++i)for(unsigned j=0;j<16;++j){
        memset(aa,0xa5,sizeof aa);memset(bb,0x5a,sizeof bb);
        unsigned char *a=aa+8+i,*b=bb+8+j;pattern(a);memcpy(b,a,88);
        memcpy(savedA,aa,sizeof aa);memcpy(savedB,bb,sizeof bb);
        if(!both(a,b,true))return 1;++r[1];
        if(!both(a,a,true)||!both(b,b,true))return 2;r[2]+=2;
        for(unsigned k=0;k<704;++k){
            b[k>>3]^=(unsigned char)(1u<<(k&7));if(!both(a,b,false))return 3;
            b[k>>3]^=(unsigned char)(1u<<(k&7));++r[3];
        }
        // Contiguous keys and independent allocation-like mutations at first,
        // middle, last, and three disjoint bytes (with complete restoration).
        for(unsigned k=0;k<4;++k){
            unsigned p=next()%88,q=(p+23)%88,u=(p+57)%88;b[p]^=0x80;b[q]^=0x43;b[u]^=0x10;
            if(!both(a,b,false))return 4;b[p]^=0x80;b[q]^=0x43;b[u]^=0x10;
            if(!both(a,b,true))return 5;++r[4];
        }
        if(memcmp(aa,savedA,sizeof aa)||memcmp(bb,savedB,sizeof bb))return 6;r[5]+=2;
    }
    // Deliberately overlapping input objects, meaningful for raw equality.
    for(unsigned n=1;n<=31;++n){
        memset(aa,0x9a,sizeof aa);if(!both(aa,aa+n,true))return 7;
        aa[n+87]^=1;if(!both(aa,aa+n,false))return 8;++r[6];
    }
    pattern(aa);memcpy(bb,aa,88);const uint32_t before=rdmx(),nmode=(allowed()&64)?16u:8u;
    const uint16_t cw=rdcw();unsigned bad=0;
    for(unsigned mode=0;mode<nmode&&!bad;++mode){
        uint32_t mx=((before|0x1f80u)&~0xe07fu)|((mode&3u)<<13)|(((mode>>2)&1u)<<15)|((mode>>3)<<6);
        for(unsigned k=0;k<3;++k){
            // Preserve planted sticky flags, or use unmasked *clean* state.
            uint32_t want=k==0?mx:k==1?mx|0x2fu:mx&~0x1fbfu;
            wrmx(want);uint16_t sw=rdsw();
            if(!both(aa,bb,true))bad=9;bb[k?34:86]^=0x80;
            if(!both(aa,bb,false))bad=10;bb[k?34:86]^=0x80;
            if(rdmx()!=want||rdsw()!=sw||rdcw()!=cw)bad=11;
            ++r[7];if(k==2)++r[8];else if(k==1)++r[9];
        }
        r[10]|=1u<<mode;
    }
    wrmx(before);if(bad)return (int)bad;
    if(r[1]!=256||r[2]!=512||r[3]!=180224||r[4]!=1024||r[5]!=512||r[6]!=31||
       r[7]!=3*nmode||r[8]!=nmode||r[9]!=nmode||r[10]!=(1u<<nmode)-1)return 12;
    if(!xbox_DrawKeyEqual(aa,bb,0))return 13;r[11]=1;
    int e=guard_pages();if(e)return e;if(r[12]!=4||r[13]!=7)return 46;
    r[14]=nmode;return 0;
}
int main(void){volatile uint32_t* r=xbox_draw_key88_receipt;r[0]=UINT32_C(0x4b593838);
    int err=verify();r[15]=(unsigned)err;r[16]=err?UINT32_C(0x4641494c):UINT32_C(0x50415353);
#ifdef RS3D_KEY88_HOST
    printf("%s",err?"FAIL":"PASS");for(unsigned i=0;i<17;++i)printf(" %u",r[i]);puts("");
#else
    for(;;)Sleep(1000);
#endif
    return err?1:0;
}
