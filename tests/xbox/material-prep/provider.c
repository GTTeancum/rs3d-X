// Actual NXDK shim flow; only GPU, heap observation and fatal termination mocked.
// An input remains caller-owned even when real validation rejects it.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "xbox/bgfx_texture.h"
#define CHECK(e) do{if(!(e)){fprintf(stderr,"%d: %s\n",__LINE__,#e);exit(1);}}while(0)
static jmp_buf failure;static unsigned allocations,releases,attempts,rejections,fatals,logs;
static void *owned;static const uint8_t *want;
static uint8_t cpu[64],gpu[64];static bool reject_native,fail_alloc;
void *trace_malloc(size_t size){CHECK(!owned);if(fail_alloc)return NULL;allocations++;return owned=malloc(size);}
void trace_free(void *p){if(p){CHECK(p==owned);free(p);owned=NULL;releases++;}}
_Noreturn void trace_abort(void){fatals++;longjmp(failure,1);}
void re_Log(const char *fmt,...){(void)fmt;logs++;}
bool xbox_NvTextureCreate(XboxNvTexture *t,uint32_t w,uint32_t h,const uint8_t *data,uint32_t pitch)
{CHECK(!data&&w==4&&h==4&&pitch==16);*t=(XboxNvTexture){gpu,w,h,16,true};return true;}
void xbox_NvTextureDestroy(XboxNvTexture *t){CHECK(t->memory==gpu);*t=(XboxNvTexture){0};}
bool xbox_NvTextureUpdate(XboxNvTexture *t,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t *data,uint32_t pitch)
{
    attempts++;CHECK(t->memory==gpu);
    if(!data||reject_native||w!=4||h!=4||x||y||pitch!=16){rejections++;return false;}
    CHECK(data==want);memcpy(gpu,data,64);return true; // CPU input is never retained by the mock
}
#define FAIL(expr) do{unsigned before=fatals;if(!setjmp(failure)){expr;CHECK(false);}CHECK(fatals==before+1&&logs==fatals);}while(0)
int main(void)
{
    bgfx_texture_handle_t h=bgfx_create_texture_2d(4,4,false,1,BGFX_TEXTURE_FORMAT_RGBA8,0,NULL,0);CHECK(h.idx==0);
    for(unsigned i=0;i<sizeof cpu;i++)cpu[i]=(uint8_t)(i*17+5);
    want=cpu;xbox_BgfxUploadBorrowedRGBA8(h.idx,4,4,cpu,64);CHECK(!memcmp(cpu,gpu,64));
    cpu[0]^=0x80;CHECK(gpu[0]!=cpu[0]); // copied before return
    unsigned before=attempts;
    FAIL(xbox_BgfxUploadBorrowedRGBA8(65535,4,4,cpu,64));
    FAIL(xbox_BgfxUploadBorrowedRGBA8(h.idx,0,4,cpu,64));
    FAIL(xbox_BgfxUploadBorrowedRGBA8(h.idx,4,4,cpu,63));CHECK(attempts==before);
    FAIL(xbox_BgfxUploadBorrowedRGBA8(h.idx,4,4,NULL,64));
    reject_native=true;FAIL(xbox_BgfxUploadBorrowedRGBA8(h.idx,4,4,cpu,64));reject_native=false;
    CHECK(attempts==before+2&&!releases&&!allocations);
    const bgfx_memory_t *m=bgfx_alloc(64);memcpy(m->data,cpu,64);want=m->data;
    bgfx_update_texture_2d(h,0,0,0,0,4,4,m,UINT16_MAX);CHECK(!memcmp(gpu,cpu,64)&&releases==1&&!owned);
    m=bgfx_alloc(63);FAIL(bgfx_update_texture_2d(h,0,0,0,0,4,4,m,UINT16_MAX));
    m=bgfx_alloc(64);FAIL(bgfx_update_texture_2d(h,1,0,0,0,4,4,m,UINT16_MAX));
    m=bgfx_alloc(64);FAIL(bgfx_update_texture_2d(h,0,1,0,0,4,4,m,UINT16_MAX));
    m=bgfx_alloc(64);FAIL(bgfx_update_texture_2d(h,0,0,0,0,4,4,m,15));
    m=bgfx_alloc(64);reject_native=true;FAIL(bgfx_update_texture_2d(h,0,0,0,0,4,4,m,16));reject_native=false;
    FAIL(bgfx_update_texture_2d(h,0,0,0,0,4,4,NULL,16));
    bgfx_destroy_texture(h);FAIL(xbox_BgfxUploadBorrowedRGBA8(h.idx,4,4,cpu,64));
    fail_alloc=true;FAIL((void)bgfx_alloc(64));fail_alloc=false;
    CHECK(!owned&&allocations==6&&releases==6&&fatals==13&&logs==13&&rejections==3);
    printf("real provider: %u native updater calls, %u rejected and %u fatal paths; %u owned stages disposed once, no borrowed disposal\n",attempts,rejections,fatals,releases);
}
