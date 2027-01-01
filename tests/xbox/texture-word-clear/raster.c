// Native owning allocator in both arms. Poison the returned WC allocation
// before its mandatory zero so a zero-filled OS page cannot hide an omission.
#include "xbox/nv2a_draw.h"
#include "xbox/texture_clear_words.h"
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
enum{PIXELS=640*480,N=5};
static const unsigned widths[N]={1,64,8,13,25},heights[N]={1,64,4,9,13};
static const uint32_t colors[N]={0xffff0000u,0xff00ff00u,0xff0000ffu,0xffffff00u,0xff00ffffu};
static const uint32_t bg=0xff112233u;
static uint32_t gold[PIXELS],pass,n;
static uint8_t src[64*(64+3)*4];
volatile uint32_t xbox_word_clear[16],xbox_word_clear_fail[8];
static void fail(uint32_t code){xbox_word_clear[14]=code;xbox_word_clear[15]=0x4641494c;for(;;)Sleep(1000);}
#define REQ(x) do{if(!(x))fail(__LINE__);}while(0)
bool wordClearFixture(void *p,size_t bytes){
    REQ(p&&bytes>=4&&!(bytes&3u)&&!((uintptr_t)p&3u));volatile uint32_t *dst=p;
    for(size_t i=0;i<bytes/4;++i)dst[i]=0xa5b6c7d8u;
    __asm__ volatile("sfence":::"memory");
    for(size_t i=0;i<bytes/4;++i)REQ(dst[i]==0xa5b6c7d8u);
    xbox_word_clear[1+pass]+=bytes;++xbox_word_clear[3+pass];
    // Returning false executes the untouched original memset in the actual constructor.
    if(!pass)return false;
    REQ(xbox_TryZeroTextureWords(p,bytes));++xbox_word_clear[5];return true;
}
static uint32_t mort(unsigned x,unsigned y,unsigned w,unsigned h){
 uint32_t out=0,mask=1;for(unsigned b=1;b<w||b<h;b<<=1){
   if(b<w){if(x&b)out|=mask;mask<<=1;}
   if(b<h){if(y&b)out|=mask;mask<<=1;}
 }return out;
}
static void fill(unsigned w,unsigned h,unsigned pitch,uint32_t c){
 memset(src,0xe4,sizeof src);for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
    uint8_t *q=src+y*pitch+4*x;q[0]=c>>16;q[1]=c>>8;q[2]=c;q[3]=c>>24;
 }
}
static void contents(const XboxNvTexture *t,uint32_t c,uint32_t replacement,bool updated){
 const unsigned w=t->width,h=t->height,p=t->pitch/4;const volatile uint32_t *d=t->memory;
 for(unsigned y=0;y<h;++y)for(unsigned x=0;x<p;++x){
    unsigned i=t->swizzled?mort(x,y,w,h):y*p+x;
    uint32_t expected=x>=w?0:(updated&&x<(w+1)/2&&y<(h+1)/2?replacement:c);
    if(d[i]!=expected){xbox_word_clear_fail[0]=n;xbox_word_clear_fail[1]=pass;
       xbox_word_clear_fail[2]=i;xbox_word_clear_fail[3]=expected;xbox_word_clear_fail[4]=d[i];REQ(false);}
    xbox_word_clear[6+pass]+=4;
 }
}
static void draw(const XboxNvTexture *t,unsigned updated){
 const float x0=16+n*120,y0=64+updated*128,x1=x0+64,y1=y0+64;
 const float x[6]={x0,x1,x0,x1,x1,x0},y[6]={y0,y0,y1,y0,y1,y1};
 D3DTLVERTEX v[6];for(unsigned i=0;i<6;++i)v[i]=(D3DTLVERTEX){x[i],y[i],0.5f,1.0f,0xffffffff,0xff000000,0.25f,0.25f};
 XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_VERTEX,.clamp_u=true,.clamp_v=true,.rgba_write_mask=15,.scissor={0,0,640,480}};
 REQ(xbox_NvDrawTL(v,6,&s,t));++xbox_word_clear[8+pass];
}
static void frame(bool current){
 uint32_t pitch=0;const uint32_t *fb=current?xbox_NvReadBack(&pitch):xbox_NvReadPresented(&pitch);
 REQ(fb&&pitch==2560&&fb[1]==bg);
 for(unsigned i=0;i<N;++i){
   uint32_t a=i==2||i==4?colors[i]:0xff000000u;
   REQ(fb[80*640+32+i*120]==a);
   REQ(fb[208*640+32+i*120]==colors[(i+1)%N]);
 }
 for(unsigned i=0;i<PIXELS;++i){if(!pass&&current)gold[i]=fb[i];else {
    if(gold[i]!=fb[i]){xbox_word_clear_fail[2]=i;xbox_word_clear_fail[3]=gold[i];xbox_word_clear_fail[4]=fb[i];REQ(false);}
 }}
 xbox_word_clear[current?10:11]+=PIXELS;
}
int main(void){
 xbox_word_clear[0]=0x545a4552;REQ(xbox_NvInit());
 for(pass=0;pass<2;++pass){
   XboxNvTexture t[N]={0};REQ(xbox_NvBegin(bg));
   for(n=0;n<N;++n){
      unsigned w=widths[n],h=heights[n],sp=(w+3)*4;bool supplied=n==2||n==4;
      fill(w,h,sp,colors[n]);unsigned old=xbox_word_clear[3+pass];
      REQ(!xbox_NvTextureCreate(&t[n],0,h,NULL,0)&&!xbox_NvTextureCreate(&t[n],1025,h,NULL,0)&&
          !xbox_NvTextureCreate(&t[n],w,h,src,w*4-1)&&xbox_word_clear[3+pass]==old);
      REQ(xbox_NvTextureCreate(&t[n],w,h,supplied?src:NULL,supplied?sp:0));
      REQ(t[n].width==w&&t[n].height==h&&t[n].swizzled==(n<3)&&
          t[n].pitch==(n<3?w*4:((w*4+63)&~63u))&&xbox_word_clear[3+pass]==old+1);
      REQ(!xbox_NvTextureCreate(&t[n],w,h,NULL,0)&&xbox_word_clear[3+pass]==old+1);
      uint32_t before=supplied?colors[n]:0;
      contents(&t[n],before,0,false);draw(&t[n],0);
      unsigned ww=(w+1)/2,hh=(h+1)/2;sp=(ww+2)*4;
      fill(ww,hh,sp,colors[(n+1)%N]);REQ(xbox_NvTextureUpdate(&t[n],0,0,ww,hh,src,sp));
      contents(&t[n],before,colors[(n+1)%N],true);draw(&t[n],1);xbox_word_clear[12]+=4;
   }
   frame(true);REQ(xbox_NvPresent());frame(false);
   for(n=0;n<N;++n)xbox_NvTextureDestroy(&t[n]);
 }
 REQ(xbox_NvShutdown());xbox_word_clear[15]=0x50415353;
 for(;;)Sleep(1000);
}
