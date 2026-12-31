// Synthetic data, actual source converter, opaque material allocator, locks,
// palette mutation and physical-upload boundary. No title assets.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned calls,fail_at;static size_t live,peak;static struct {void*p;size_t n;} own[8192];
static void *tcalloc(size_t a,size_t b){if(++calls==fail_at)return NULL;void*p=calloc(a,b);
 if(p){unsigned i=0;while(i<8192&&own[i].p)i++;if(i==8192)abort();own[i].p=p;own[i].n=a*b;
 live+=a*b;if(live>peak)peak=live;}return p;}
static void tfree(void*p){if(!p)return;unsigned i=0;while(i<8192&&own[i].p!=p)i++;
 if(i==8192){free(p);return;}live-=own[i].n;own[i].p=NULL;free(p);}
#define calloc tcalloc
#define free tfree
#include "bgfx_glue/modern_tex.c"
#undef calloc
#undef free
#include "dx_glue/d3d.h"
ModernOptions g_modernOptions;
D3DTexRecord *g_d3dTextures[2048];D3DState g_menuScaleD3D;
unsigned char re_image[0x400000] __asm__("re_image");
void __fastcall hal_BlitSetInvertAlpha(u8 v){g_halBlitInvertAlpha=v;}
void* __stdcall gsys_malloc(u32 n,u32 tag){(void)tag;return malloc(n);}
void __stdcall gsys_free(void*p){free(p);}
RE_HOOK(0x005846F0,gsys_malloc);
RE_HOOK(0x00584960,gsys_free);
static unsigned random_state=7,tries,updates,destroys,marks,nopal,shortpal,fullpal,replaced,refused;
static uint64_t potential;
static void ensure(int ok){if(!ok)abort();}
static unsigned step(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static void put(const void*p,size_t n){if(fwrite(p,1,n,stdout)!=n)abort();}
static void word(unsigned n){put(&n,sizeof n);}
static struct {unsigned active,w,h;} handles[128];
const bgfx_memory_t *bgfx_alloc(uint32_t n){bgfx_memory_t*m=malloc(sizeof *m+n);ensure(m!=NULL);m->size=n;m->data=(void*)(m+1);return m;}
bgfx_texture_handle_t bgfx_create_texture_2d(uint16_t w,uint16_t h,bool mips,uint16_t layers,bgfx_texture_format_t format,uint64_t flags,const bgfx_memory_t*m,uint64_t ext){
 ensure(!mips&&layers==1&&format==BGFX_TEXTURE_FORMAT_RGBA8&&!flags&&!m&&!ext);
 unsigned i=0;while(i<128&&handles[i].active)i++;ensure(i<128);handles[i].active=1;handles[i].w=w;handles[i].h=h;word(11);word(i);return (bgfx_texture_handle_t){(u16)i};}
void bgfx_destroy_texture(bgfx_texture_handle_t h){ensure(h.idx<128&&handles[h.idx].active);handles[h.idx].active=0;++destroys;word(22);word(h.idx);}
void bgfx_update_texture_2d(bgfx_texture_handle_t h,uint16_t layer,uint8_t level,uint16_t x,uint16_t y,uint16_t w,uint16_t ht,const bgfx_memory_t*m,uint16_t pitch){
 ensure(h.idx<128&&handles[h.idx].active&&!layer&&!level&&!x&&!y&&w==handles[h.idx].w&&ht==handles[h.idx].h&&pitch==UINT16_MAX&&m->size==(unsigned)w*ht*4);
 word(33);word(h.idx);word(m->size);put(m->data,m->size);free((void*)m);++updates;}
static u8 src[32*32*4],pal[1024],animation[32*32*4+768];static const u16 kinds[]={HALTEX_CI4,HALTEX_CI8,HALTEX_RGBA32,HALTEX_I8};
int main(void)
{
 for(unsigned i=0;i<sizeof src;i++)src[i]=step()>>24;
 for(unsigned i=0;i<sizeof pal;i++)pal[i]=step()>>24;
 u8*mips[1]={src};u16 ids[16];u32 key=0x335577;
 for(unsigned wave=0;wave<9;wave++){
   for(unsigned j=0;j<16;j++){
      unsigned sel=(j+wave)%4;u16 flags=kinds[sel];if((j+wave)%3==0)flags|=HALTEXF_ALPHA;else if((j+wave)%3==1)flags|=HALTEXF_COLOURKEY;
      u16 pc=sel==0?16:sel==1?256:0;size_t held=live;
      if(j==0)for(unsigned k=1;k<=2;k++){fail_at=calls+k;ensure(modern_TexCreate(UINT16_MAX,mips,pal,16,16,flags,1,0,&key)==UINT16_MAX);ensure(live==held);fail_at=0;refused++;}
      ids[j]=modern_TexCreate(UINT16_MAX,mips,pal,16+(j&1)*16,16,flags,1,0,&key);ensure(ids[j]!=UINT16_MAX);
      ModernTex*t=s_tex[ids[j]];ensure(t&&t->palCount==pc);uint32_t meta=(uint32_t)(live-held-t->byteSize);
#if defined(RS3D_NV2A_PALETTE_STORAGE)
      ensure(meta==sizeof(ModernTex)+pc*3);
#else
      ensure(meta==sizeof(ModernTex));
#endif
      potential+=768-pc*3;if(!pc)nopal++;else if(pc==16)shortpal++;else fullpal++;
      word(t->byteSize);word(t->palCount);put(t->texels,t->byteSize);if(pc)put(t->palette,pc*3u);
      u16 id=ids[j];HalTexLock lock={0};modern_TexLock(id,&lock);
      ensure(lock.bufferSize==t->byteSize+pc*3u);word(lock.bufferSize);ensure(modern_TexBind(id)!=UINT16_MAX);
      unsigned oldu=updates;(void)modern_TexBind(id);ensure(updates==oldu);
      for(unsigned k=0;k<lock.bufferSize;k++)animation[k]=step()>>24;
      if(t->paletted&&pc==16)memset(animation,0xff,t->byteSize); // every index above 15 falls back to entry zero
      modern_TexUnlock(&lock,animation);(void)modern_TexBind(id);
      for(unsigned k=0;k<5;k++){u8 start=k?3:0;u16 count=k==3?0:k==4?255:4;
         word(modern_TexRotatePalette(id,start,count,k&1?-1:1));(void)modern_TexBind(id);++marks;}
      f32 rgb[3];ensure(modern_TexColor(id,.25f,.75f,rgb));put(rgb,sizeof rgb);
      hal_BlitSetInvertAlpha(0);tries++;
   }
   for(unsigned j=0;j<16;j+=3){u16 slot=ids[j];ids[j]=modern_TexCreate(slot,mips,pal,16,16,HALTEX_RGBA32|HALTEXF_ALPHA,1,0,&key);ensure(ids[j]==slot);(void)modern_TexBind(ids[j]);++replaced;}
   modern_TexFreeAll();ensure(!live);modern_TexDestroyPending();for(unsigned k=0;k<128;k++)ensure(!handles[k].active);
 }
 fprintf(stderr,"descriptor=%zu resident-wave-peak=%zu classes=%u/%u/%u emitted=%u rotations=%u updates=%u drops=%u replacements=%u allocation-refusals=%u potential cumulative=%llu\n",sizeof(ModernTex),peak,nopal,shortpal,fullpal,tries,marks,updates,destroys,replaced,refused,(unsigned long long)potential);
 return 0;
}
