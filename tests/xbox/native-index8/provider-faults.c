// Allocation/fault oracle. The real material binder, bulk RGBA
// converter, and native bgfx handle table run unchanged in this process;
// only kernel allocation/GPU stores and fatal platform exit are substituted.
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include "xbox/bgfx_texture.h"
#include "xbox/native_index8.h"
#include "bgfx_glue/modern_tex.c"
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};
#define REQUIRE(c) do{if(!(c)){fprintf(stderr,"fixture contract %d: %s\n",__LINE__,#c);abort();}}while(0)
static jmp_buf failed;static unsigned expect_fatal,logs,fatals,p8_try,rgba_try,p8_store,rgba_store,killed;
static bool deny_index,deny_rgba,deny_update;static uint8_t mirror[64*64*4];
static void trace(const uint8_t *i,const uint8_t *p,unsigned e){
 for(unsigned j=0;j<64*64;++j){unsigned k=(i[j]<e?i[j]:0)*3;memcpy(mirror+j*4,p+k,3);mirror[j*4+3]=255;}
}
void re_Log(const char*f,...){(void)f;++logs;}
_Noreturn void fake_abort(void){++fatals;if(expect_fatal)longjmp(failed,1);abort();}
bool xbox_NvTextureCreate(XboxNvTexture*t,uint32_t w,uint32_t h,const uint8_t*a,uint32_t stride){
 ++rgba_try;REQUIRE(!t->memory&&w==64&&h==64&&!a&&stride==256);if(deny_rgba)return false;
 *t=(XboxNvTexture){.memory=mirror,.width=w,.height=h,.pitch=w*4,.swizzled=true};return true;
}
bool xbox_NvTextureUpdate(XboxNvTexture*t,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t*a,uint32_t stride){
 REQUIRE(!t->indexed8&&t->memory==mirror&&!x&&!y&&w==64&&h==64&&stride==256&&a);++rgba_store;if(deny_update)return false;memcpy(mirror,a,64*64*4);return true;
}
bool xbox_NvIndex8Create(XboxNvTexture*t,uint32_t w,uint32_t h,uint32_t n,uint32_t ent){
 ++p8_try;REQUIRE(!t->memory&&xbox_Index8Plan(w,h,n,ent,&(XboxIndex8Plan){0}));if(deny_index)return false;
 *t=(XboxNvTexture){.memory=mirror,.width=w,.height=h,.pitch=w,.swizzled=true,.indexed8=true};return true;
}
bool xbox_NvIndex8Update(XboxNvTexture*t,const uint8_t*i,uint32_t n,const uint8_t*p,uint32_t e){
 REQUIRE(t->indexed8&&t->memory==mirror&&n==4096&&i&&p&&e==16);++p8_store;if(deny_update)return false;trace(i,p,e);return true;
}
void xbox_NvTextureDestroy(XboxNvTexture*t){REQUIRE(t->memory==mirror);++killed;*t=(XboxNvTexture){0};}
static ModernTex*record(unsigned flags){
 ModernTex*t=calloc(1,sizeof(ModernTex)
#ifdef RS3D_NV2A_PALETTE_STORAGE
 +48
#endif
 );REQUIRE(t);t->srcW=t->w=t->srcH=t->h=64;t->flags=flags;t->palCount=16;t->paletted=1;t->dirty=1;t->byteSize=4096;t->handle=65535;
 t->texels=malloc(4096);REQUIRE(t->texels);for(unsigned j=0;j<4096;j++)t->texels[j]=(uint8_t)(j*43u+7);
 for(unsigned j=0;j<48;j++)t->palette[j]=(uint8_t)(j*19+7);s_tex[0]=t;return t;
}
static void allbytes(ModernTex*t){
 for(unsigned i=0;i<4096;i++){unsigned k=(t->texels[i]<16?t->texels[i]:0)*3;
  REQUIRE(!memcmp(mirror+4*i,t->palette+k,3)&&mirror[4*i+3]==255);}
}
static void release(void){modern_TexFree(0);modern_TexDestroyPending();REQUIRE(!xbox_BgfxTexture(0));}
int main(void){
 ModernTex*t;u16 h;unsigned i0,g0;uint8_t old[48];
 // Smaller allocation refused, ordinary allocation succeeds. Its original
 // full upload must contain every fallback index and allocation remain owned.
 t=record(0x300);deny_index=true;h=modern_TexBind(0);REQUIRE(h==0&&p8_try==1&&rgba_try==1&&rgba_store==1&&!p8_store&&!t->dirty&&!xbox_BgfxIsIndex8(h));allbytes(t);release();
 // Both allocation paths refused. Retry exactly the same still-dirty source.
 t=record(0x300);deny_rgba=true;memcpy(old,t->palette,48);REQUIRE(modern_TexBind(0)==65535&&t->dirty==1&&!xbox_BgfxTexture(0)&&!memcmp(old,t->palette,48));
 deny_index=false;h=modern_TexBind(0);REQUIRE(!h&&p8_try==3&&rgba_try==2&&p8_store==1&&!t->dirty&&xbox_BgfxIsIndex8(h));allbytes(t);
 // Real provider rejects update failure loudly, never clears dirty or frees
 // caller-owned source; only the fixture catches the exit so it can inspect.
 t->dirty=1;deny_update=true;expect_fatal=1;
 if(!setjmp(failed)){(void)modern_TexBind(0);REQUIRE(false);}expect_fatal=0;
 REQUIRE(fatals==1&&logs==1&&t->dirty&&xbox_BgfxIsIndex8(0)&&!memcmp(old,t->palette,48));
 deny_update=false;REQUIRE(modern_TexBind(0)==0&&!t->dirty);allbytes(t);release();
 // Unsupported kind flag never asks the index allocator (while retaining
 // original plain converted data), even though costs favor indexed.
 deny_rgba=false;t=record(HALTEXF_ALPHAPLANE8);i0=p8_try;g0=rgba_try;REQUIRE(modern_TexBind(0)==0&&p8_try==i0&&rgba_try==g0+1&&!xbox_BgfxIsIndex8(0));allbytes(t);release();
 // Real native shim rejects mip creation, then leaving mip mode creates p8.
 t=record(0x300);g_modernOptions.filter=MODERN_FILTER_MIPMAPS;i0=p8_try;g0=rgba_try;
 REQUIRE(modern_TexBind(0)==65535&&t->dirty&&p8_try==i0&&rgba_try==g0);g_modernOptions.filter=MODERN_FILTER_ORIGINAL;
 REQUIRE(modern_TexBind(0)==0&&xbox_BgfxIsIndex8(0));allbytes(t);release();
 REQUIRE(killed==4);printf("actual binder + bgfx handle provider: %u index attempts/%u RGBA attempts, %u indexed/%u ordinary updates, %u distinct releases, %u real provider fatal; all fallback and retry bytes exact\n",p8_try,rgba_try,p8_store,rgba_store,killed,fatals);
}
