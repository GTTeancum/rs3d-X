// Original converter -> modern_tex -> bgfx shim -> native GPU texture -> executor runs.
// Synthetic source pixels, same stand-in strategy as tests/renderer/modern_driver.c.
#include <windows.h>
#include <hal/debug.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "re/hook.h"
#include "bgfx_glue/modern.h"
#include "xbox/bgfx_texture.h"
#include "xbox/modern_submit.h"
#include "world/world_map.h"

unsigned char re_image[0x400000] __asm__("re_image");
D3DTexRecord *g_d3dTextures[2048];
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};

volatile uint32_t xbox_dl_receipt[16];
static void fail(const char *s)
{
    debugPrint("Native device fixture: %s\n",s);
    uint32_t h=2166136261u;
    while(*s)h=(h^(uint8_t)*s++)*16777619u;
    xbox_dl_receipt[14]=h;xbox_dl_receipt[15]=0x4641494c;
    for(;;)Sleep(1000);
}

// Same fixture allocator/free/assert contract as the public renderer test.
// Real allocation/free and exact original invert-alpha state setter.
static void* __stdcall TestMalloc(u32 size,u32 tag){(void)tag;return malloc(size);}
static void __stdcall TestFree(void *p){free(p);}
static void __cdecl TestAssert(const char *e,const char *f,int l){(void)f;(void)l;fail(e);}
void __fastcall hal_BlitSetInvertAlpha(u8 invert){g_halBlitInvertAlpha=invert;}
RE_HOOK(0x005846F0,TestMalloc);
RE_HOOK(0x00584960,TestFree);
RE_HOOK(0x0059DCF0,TestAssert);
RE_HOOK(0x0057C8D0,hal_BlitSetInvertAlpha);
void re_Log(const char *fmt,...)
{
    char b[512];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);
    debugPrint("%s\n",b);
}


// Actual executor and real lighting/heightmap sources are linked. Timing
// is a fixture observation seam; no world terrain should be queried here.
WorldMap world_hmap;
// Exact legacy math binding used by the native CRT adapter.
__asm__ (".text\n.globl re_fn_0x005A3E10\nre_fn_0x005A3E10:\n jmp _re_CIacos");
static unsigned timer_enter,timer_leave;
void hal_TimerStartRender(void){++timer_enter;}
void hal_TimerStopRender(void){++timer_leave;}
f32 __cdecl World_GetHeight(f32 x,f32 z,void *cache,void *out){
    (void)x;(void)z;(void)cache;(void)out;fail("unexpected terrain query");return 0;
}
ModernOptions modern_Used(void){return g_modernOptions;}
static void require(bool ok,const char *why){if(!ok)fail(why);}
static uint32_t lock_color(bool back,uint32_t expected)
{
    HalFrameBufferInfo info;
    require(modern_LockFrameBuffer(back?0x80:0,&info),"lock");
    require(info.width==640 && info.height==440 && info.pitch==640*info.bpp/8,"mode info");
    u32 i=200*640+300;
    u32 c=info.bpp==16?((u16*)info.pixels)[i]:((u32*)info.pixels)[i];
    require(c==expected,"pixel");
    require(modern_UnlockFrameBuffer(),"unlock");
    return c;
}
static void shell_color(u16 color)
{
    HalFrameBufferInfo info;
    require(modern_LockFrameBuffer(0,&info)&&info.bpp==16,"shell 565");
    for(unsigned i=0;i<640*480;++i)((u16*)info.pixels)[i]=color;
    require(modern_UnlockFrameBuffer(),"shell present");
}
static void submit(uint32_t color)
{
    HalDLBlock block={0};
    HalDLClear clear={DLOP_CLEAR,1,1,0,(u8)(color>>16),(u8)(color>>8),(u8)color,(u8)(color>>24)};
    memcpy(block.data,&clear,sizeof clear);
    block.data[sizeof clear]=DLOP_END;
    require(modern_RenderFrame(block.data),"actual display list clear");
}
static void displayed(unsigned slot,u32 expected)
{
    u32 pitch=0;const uint32_t *p=xbox_NvReadPresented(&pitch);
    require(p&&pitch>=640*4,"display pointer");
    u32 c=*(const uint32_t*)((const uint8_t*)p+200*pitch+300*4);
    xbox_dl_receipt[slot]=c;
    require(c==expected,"display color");
}
#if defined(RS3D_TEST_TERRAIN_KEY_NATIVE)
#include "terrain_base_key_native.h"
#endif
int main(void)
{
    xbox_dl_receipt[0]=0x5253444c;
    VideoDeviceList list={0};modern_EnumerateDevices(&list);
    require(list.count==1&&list.numModes[0]==2&&modern_SelectByName(&list,"nv2a")==0,"device enumeration");
    require(!modern_Init(1280,960,16,0,0,1,0),"refuse nonstock");
    require(modern_Init(640,440,16,20,20,1,0),"native device init");
    modern_TexInit();
    displayed(1,0xff000000);
    submit(0xffff0000);
    xbox_dl_receipt[2]=lock_color(true,0xf800);
    shell_color(0x07e0);displayed(3,0xff00ff00);
    xbox_dl_receipt[4]=lock_color(true,0xf800);
    modern_Flip();displayed(5,0xffff0000);
    xbox_dl_receipt[6]=lock_color(true,0x07e0);
    submit(0xff0000ff);modern_Flip();displayed(7,0xff0000ff);
    xbox_dl_receipt[8]=lock_color(true,0xf800);
    require(modern_SetMode(640,440,32,20,20,1),"change mode");
    displayed(9,0xff000000);
    submit(0xff123456);
    xbox_dl_receipt[10]=lock_color(true,0x123456);
    modern_Flip();displayed(11,0xff123456);
    require(timer_enter==3&&timer_leave==3&&modern_SetGamma(1.3f),"reset and gamma");
#if defined(RS3D_TEST_TERRAIN_KEY_NATIVE)
    verify_terrain_key_native();
#endif
    modern_TexFreeAll();modern_Shutdown();
    xbox_dl_receipt[12]=1;xbox_dl_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
