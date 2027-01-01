// Ordinary CPU producer and cache predicate, compiled twice, not a simulated framebuffer.
#include "xbox/modern_state.h"
#include <bgfx/c99/bgfx.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#ifdef SCISSOR_HOST
#include <stdio.h>
#ifdef __unix__
#include <sys/mman.h>
#include <unistd.h>
#endif
#else
#include <windows.h>
#endif
volatile uint32_t xbox_scissor_cpu[16];static uint32_t seen_copy[2],seen_cmp[2],rng=0x9834ada1;
static uint32_t random_s(void){rng=rng*1664525u+1013904223u;return rng;}
#define ARM(V) \
bool state##V(const ModernDraw*,XboxNvState*); bool pre##V(const ModernDraw*,bool); \
bool raster##V(const XboxNvState*,const XboxNvState*); \
void copy##V(uint16_t*,const uint16_t*); bool equal##V(const uint16_t*,const uint16_t*)
ARM(Ref);ARM(Opt);
void *scCopyRef(void *d,const void*s,size_t n){if(n==8)++seen_copy[0];return memcpy(d,s,n);}
void *scCopyOpt(void *d,const void*s,size_t n){if(n==8)++seen_copy[1];return memcpy(d,s,n);}
int scCmpRef(const void *l,const void *r,size_t n){if(n==8)++seen_cmp[0];return memcmp(l,r,n);}
int scCmpOpt(const void *l,const void *r,size_t n){if(n==8)++seen_cmp[1];return memcmp(l,r,n);}
#define REQ(x) do{if(!(x))return __LINE__;}while(0)
typedef struct ScGuard {uint16_t a[12];} ScGuard;
static int bytes(void){
 for(unsigned lo=0;lo<4;++lo)for(unsigned ro=0;ro<4;++ro)for(unsigned bit=0;bit<=64;++bit){
    ScGuard l,r,old,da,db,exp;for(unsigned i=0;i<12;++i)l.a[i]=(uint16_t)random_s();
    memset(&r,0xc7,sizeof r);memcpy(r.a+ro,l.a+lo,8);
    if(bit<64)r.a[ro+bit/16]^=(uint16_t)(1u<<(bit%16));
    memcpy(&old,&l,sizeof l);
    bool expect=bit==64;
    REQ(equalRef(l.a+lo,r.a+ro)==expect&&equalOpt(l.a+lo,r.a+ro)==expect);
    memset(&da,0x91,sizeof da);memcpy(&db,&da,sizeof da);memcpy(&exp,&da,sizeof da);
    memcpy(exp.a+lo,r.a+ro,8);copyRef(da.a+lo,r.a+ro);copyOpt(db.a+lo,r.a+ro);
    REQ(!memcmp(&da,&exp,sizeof da)&&!memcmp(&db,&exp,sizeof db)&&!memcmp(&l,&old,sizeof l));
    ++xbox_scissor_cpu[1];
 }
#ifdef SCISSOR_HOST
#ifdef __unix__
 // The last valid 8 bytes abut a genuinely inaccessible guard page.
 const long ps=sysconf(_SC_PAGESIZE);REQ(ps>0);
 unsigned char *p=mmap(0,4*(size_t)ps,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 REQ(p!=MAP_FAILED);REQ(mprotect(p+ps,ps,PROT_NONE)==0&&mprotect(p+3*ps,ps,PROT_NONE)==0);
 uint16_t *l=(uint16_t*)(p+ps-8),*r=(uint16_t*)(p+3*ps-8);
 for(unsigned i=0;i<4;++i)l[i]=(uint16_t)random_s();
 copyRef(r,l);REQ(equalRef(l,r));memset(r,0,8);copyOpt(r,l);REQ(equalOpt(l,r));
 for(unsigned i=0;i<4;++i){r[i]^=0x8000;REQ(!equalOpt(l,r));r[i]^=0x8000;}
 REQ(munmap(p,4*(size_t)ps)==0);++xbox_scissor_cpu[9];
#endif
#endif
 return 0;
}
static int states(void){
 const uint64_t writes[]={BGFX_STATE_WRITE_R,BGFX_STATE_WRITE_G,BGFX_STATE_WRITE_B,BGFX_STATE_WRITE_A,BGFX_STATE_WRITE_Z};
 const uint64_t blends[]={0,BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA,BGFX_STATE_BLEND_INV_SRC_ALPHA),
                            BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_ONE)};
 const uint64_t dep[]={0,BGFX_STATE_DEPTH_TEST_LESS,BGFX_STATE_DEPTH_TEST_LEQUAL,BGFX_STATE_DEPTH_TEST_ALWAYS};
 const uint64_t culls[]={0,BGFX_STATE_CULL_CW,BGFX_STATE_CULL_CCW};
 for(unsigned i=0;i<8192;++i){
   ModernDraw d={0};d.texture=i%17;d.colorSource=i%3;d.alphaSource=(i>>2)%3;d.dropAlpha0=i&1;d.fog=(i>>3)&1;
   d.fogColor=random_s();d.state=blends[(i>>3)%3]|culls[(i>>6)%3]|dep[(i>>8)&3];
   for(unsigned j=0;j<5;++j)if(i&(1u<<j))d.state|=writes[j];
   if(i&4)d.sampler|=BGFX_SAMPLER_U_CLAMP;if(i&8)d.sampler|=BGFX_SAMPLER_V_CLAMP;
   if(i&2)d.sampler|=BGFX_SAMPLER_POINT;
#ifdef RS3D_NV2A_ORIGINAL_DITHER
   d.original_dither=(i>>4)&1;
#endif
   d.scissor[0]=random_s()%640;d.scissor[1]=random_s()%480;
   d.scissor[2]=1+random_s()%(640-d.scissor[0]);d.scissor[3]=1+random_s()%(480-d.scissor[1]);
   switch(i%16){
   case 0:d.scissor[2]=0;break;case 1:d.scissor[3]=0;break;
   case 2:d.scissor[0]=65535;break;case 3:d.scissor[3]=65535;break;case 4:d.shadowed=1;break;
   case 5:d.shiny=1;break;case 6:d.texture=UINT16_MAX;break;case 7:d.state|=UINT64_C(1)<<55;break;
   case 8:d.alphaSource=73;break;case 9:d.sampler=0x80000000u;break;
   default:break;}
   ModernDraw orig;memcpy(&orig,&d,sizeof orig);
   XboxNvState a,b;memset(&a,0xbc,sizeof a);memset(&b,0xbc,sizeof b);
   unsigned r0=seen_copy[0],o0=seen_copy[1];
   bool ra=stateRef(&d,&a),rb=stateOpt(&d,&b);
   REQ(ra==rb&&!memcmp(&a,&b,sizeof a)&&!memcmp(&d,&orig,sizeof d));
   if(ra){REQ(!memcmp(a.scissor,d.scissor,8));++xbox_scissor_cpu[3];}
   else {XboxNvState blank;memset(&blank,0xbc,sizeof blank);REQ(!memcmp(&a,&blank,sizeof a));++xbox_scissor_cpu[4];}
   REQ(seen_copy[0]==r0+ra&&seen_copy[1]==o0);
   for(unsigned j=0;j<2;++j){bool expected=ra&&(j||(a.color==XBOX_NV_VERTEX&&a.alpha==XBOX_NV_VERTEX));
      REQ(preRef(&d,j)==expected&&preOpt(&d,j)==expected);++xbox_scissor_cpu[5];}
   REQ(!stateRef(&d,NULL)&&!stateOpt(&d,NULL)&&seen_copy[0]==r0+ra&&seen_copy[1]==o0);
   ++xbox_scissor_cpu[2];
 }
 REQ(!stateRef(NULL,NULL)&&!stateOpt(NULL,NULL)&&!preRef(NULL,false)&&!preOpt(NULL,true));
 return 0;
}
static int predicates(void){
 for(unsigned i=0;i<130;++i){
    XboxNvState a={0},b={0};for(unsigned j=0;j<4;++j)a.scissor[j]=(uint16_t)random_s();b=a;
    // 0..63: every scissor bit differs, 64: exact, all preceding fields equal.
    if(i<64)b.scissor[i/16]^=(uint16_t)(1u<<(i%16));
    unsigned prefix=1;
    if(i>=65){
       switch((i-65)%8){case 0:b.cull=XBOX_NV_CULL_CW;break;case 1:b.alpha_test=true;break;
       case 2:b.depth=XBOX_NV_DEPTH_LESS;break;case 3:b.depth_write=true;break;
       case 4:b.rgba_write_mask=1;break;case 5:b.blend=XBOX_NV_BLEND_ADD;break;
       case 6:
#ifdef RS3D_NV2A_ORIGINAL_DITHER
        b.original_dither=true;break;
#else
        b.blend=XBOX_NV_BLEND_ALPHA;break;
#endif
       default:b.fog=!a.fog;break;}
       prefix=(i-65)%8==7;
    }
    unsigned oldref=seen_cmp[0],oldopt=seen_cmp[1];
    bool ra=rasterRef(&a,&b),rb=rasterOpt(&a,&b);
    REQ(ra==rb&&ra==(prefix&&i>=64)&&seen_cmp[0]==oldref+prefix&&seen_cmp[1]==oldopt);
    ++xbox_scissor_cpu[6];xbox_scissor_cpu[7]+=prefix;xbox_scissor_cpu[8]+=!prefix;
 }
 return 0;
}
int main(void){
 xbox_scissor_cpu[0]=0x53434259;int e=bytes();if(!e)e=states();if(!e)e=predicates();
 xbox_scissor_cpu[10]=seen_copy[0];xbox_scissor_cpu[11]=seen_copy[1];
 xbox_scissor_cpu[12]=seen_cmp[0];xbox_scissor_cpu[13]=seen_cmp[1];
 if(!e&&(!xbox_scissor_cpu[3]||!xbox_scissor_cpu[4]||seen_copy[1]||seen_cmp[1]))e=__LINE__;
 xbox_scissor_cpu[14]=e;xbox_scissor_cpu[15]=e?0x4641494c:0x50415353;
#ifdef SCISSOR_HOST
 for(unsigned i=0;i<16;++i)printf("%u%c",xbox_scissor_cpu[i],i==15?'\n':' ');
#else
 for(;;)Sleep(1000);
#endif
 return e?1:0;
}
