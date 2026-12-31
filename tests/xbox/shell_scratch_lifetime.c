// Synthetic host GPU ownership fixture; compile the original backend twice.
// Device reads always return their real fixture-owned image, never a previous
// CPU mirror. Every texel on every upload and readback is checked independently.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static struct {void *p;size_t n;} allocation[64];
static size_t live,peak;
static unsigned attempt,fail_at,freed;
static void *track(void *p,size_t n){
    if(p){unsigned i=0;while(i<64&&allocation[i].p)i++;if(i==64)abort();
        allocation[i].p=p;allocation[i].n=n;live+=n;if(live>peak)peak=live;}return p;
}
static void *device_malloc(size_t n){if(++attempt==fail_at)return NULL;return track(malloc(n),n);}
static void *device_calloc(size_t a,size_t b){if(++attempt==fail_at)return NULL;return track(calloc(a,b),a*b);}
static void device_free(void *p){if(!p)return;unsigned i=0;while(i<64&&allocation[i].p!=p)i++;
 if(i==64)abort();live-=allocation[i].n;allocation[i].p=NULL;free(p);++freed;}
#define malloc device_malloc
#define calloc device_calloc
#define free device_free
#include "xbox/modern_device.c"
#undef malloc
#undef calloc
#undef free

D3DState g_menuScaleD3D;
ModernOptions g_modernOptions;
int modern_AllocVerts(void){return 1;}void modern_FreeVerts(void){}
void modern_ResetState(void){}
u32 hmap_Init(void){return 1;}void hmap_Shutdown(void){}
void modern_TexDestroyPending(void){}
void re_Log(const char*fmt,...){(void)fmt;}
void debugPrint(const char*fmt,...){(void)fmt;}
static uint32_t image[2][N],emu_tex[N];
static uint8_t logical[N*4];
static bool have_expected,fail_texture;static unsigned bits,target_no,display_no,uploads,reads,flips,validates,refused,nested,cycles;
static uint32_t fresh=1234;
static uint32_t randu(void){fresh=fresh*1664525u+1013904223u;return fresh;}
static void insist(bool b){if(!b)abort();}
static void emit(unsigned x){if(fwrite(&x,1,4,stdout)!=4)abort();}
static uint32_t exact565(uint16_t v){unsigned b=v&31,g=(v>>5)&63,r=v>>11;
 return 0xff000000u|((r*8+(r/4))<<16)|((g*4+(g/16))<<8)|(b*8+(b/4));}
static uint16_t to565(uint32_t v){return ((v>>8)&0xf800)|((v>>5)&0x7e0)|((v>>3)&31);}
bool xbox_NvInitPictures(void){return true;}bool xbox_NvShutdown(void){return true;}
bool xbox_NvBeginPicture(unsigned p,bool clear,uint32_t color){insist(p<2);target_no=p;if(clear)for(unsigned i=0;i<N;i++)image[p][i]=color;return true;}
bool xbox_NvEndExtra(void){return true;}bool xbox_NvBeginDisplay(void){return true;}
bool xbox_NvCopyPictureToBack(unsigned p){insist(p<2);display_no=p;return true;}
bool xbox_NvPresent(void){++flips;return true;}
const uint32_t*xbox_NvReadPicture(unsigned p,uint32_t*pitch){insist(p<2&&pitch);*pitch=W*4;++reads;return image[p];}
bool xbox_NvTextureCreate(XboxNvTexture*t,uint32_t w,uint32_t h,const uint8_t*r,uint32_t p){
 insist(w==W&&h==H&&!r&&!p);if(fail_texture)return false;
 *t=(XboxNvTexture){emu_tex,W,H,W*4,false};return true;}
void xbox_NvTextureDestroy(XboxNvTexture*t){insist(t->memory==emu_tex);memset(t,0,sizeof *t);}
bool xbox_NvTextureUpdate(XboxNvTexture*t,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t*p,uint32_t pitch){
 insist(have_expected&&t->memory==emu_tex&&!x&&!y&&w==W&&h==H&&pitch==W*4);
 // Verify the original CPU snapshot exists before the native fence is crossed.
 for(unsigned i=0;i<N;i++){
     uint32_t want=bits==16?exact565(((uint16_t*)logical)[i]):(0xff000000u|(((uint32_t*)logical)[i]&0xffffffu));
     uint32_t got=(uint32_t)p[4*i+3]<<24|(uint32_t)p[4*i]<<16|(uint32_t)p[4*i+1]<<8|p[4*i+2];
     insist(want==got);emu_tex[i]=got;
 }
 ++uploads;validates+=N;return true;
}
bool xbox_NvDrawTL(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
 insist(v&&n==6&&t->memory==emu_tex&&s->color==XBOX_NV_TEXTURE);
 memcpy(image[target_no],emu_tex,sizeof emu_tex);return true;
}
static void inspect(unsigned backflag,unsigned pi,bool scribble){
 HalFrameBufferInfo z={0};insist(modern_LockFrameBuffer(backflag,&z)!=0);insist(z.pixels&&z.bpp==bits&&z.pitch==W*bits/8);
 unsigned bpp=bits/8;
 for(unsigned i=0;i<N;i++){
   uint32_t expect=(bits==16)?to565(image[pi][i]):(image[pi][i]&0xffffffu);
   uint32_t v=bits==16?((uint16_t*)z.pixels)[i]:((uint32_t*)z.pixels)[i];insist(expect==v);
 }
 validates+=N;if(scribble)memset(z.pixels,0xa7,bpp*N);
 if(!backflag){memcpy(logical,z.pixels,N*bpp);have_expected=true;}
 insist(modern_UnlockFrameBuffer());have_expected=false;
}
int main(void){
   // Allocation failure is transactional; neither profile keeps a CPU owner.
   fail_texture=true;insist(!modern_Init(W,H,16,0,0,0,0));insist(!live);fail_texture=false;
   for(unsigned cycle=0;cycle<2;cycle++){
      bits=cycle?32:16;insist(modern_Init(W,H,bits,0,0,0,0));unsigned f=0;
      for(unsigned frame=0;frame<48;frame++){
         if(frame&&frame%8==0){
              unsigned nb=bits==16?32:16;
              for(unsigned k=1;k<=2;k++){
                   size_t held=live;fail_at=attempt+k;
                   insist(!modern_SetMode(W,H,nb,0,0,0));insist(live==held);fail_at=0;++refused;
              }
              insist(modern_SetMode(W,H,nb,0,0,0));bits=nb;f=0;
         }
#if defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
         insist(live==(size_t)N*(bits/8+4));
#else
         insist(live==(size_t)N*(bits/4+4));
#endif
         HalFrameBufferInfo z={0},z2={0};
         insist(modern_LockFrameBuffer(0,&z)&&z.bpp==bits);
         insist(!modern_LockFrameBuffer(1,&z2)&&!modern_SetMode(W,H,bits,0,0,0));++nested;
         for(unsigned i=0;i<N;i++){
            uint32_t v=randu();if(bits==16)((uint16_t*)z.pixels)[i]=(u16)v;
            else ((uint32_t*)z.pixels)[i]=v; // high byte deliberately nonzero
         }
         memcpy(logical,z.pixels,N*(bits/8));have_expected=true;insist(modern_UnlockFrameBuffer());have_expected=false;
         insist(display_no==f);emit(image[f][(frame*3119)%N]);
         inspect(1,f^1,true);inspect(1,f^1,false);
         modern_Flip();f^=1;insist(display_no==f);inspect(0,f,false);
         emit(image[f][(frame*1297)%N]);++cycles;
      }
      modern_Shutdown();insist(!live);
   }
   emit(uploads);emit(reads);emit(flips);emit(validates);emit(refused);emit(nested);emit(cycles);
   fprintf(stderr,"frames=%u uploads=%u readbacks=%u checked-pixels=%u allocation failures=%u nested refusals=%u peak test CPU bytes=%zu no leaks\n",cycles,uploads,reads,validates,refused,nested,peak);
   return 0;
}
