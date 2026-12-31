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

unsigned char re_image[0x400000] __asm__("re_image");
D3DTexRecord *g_d3dTextures[2048];
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};

volatile uint32_t xbox_device_receipt[16];
static void fail(const char *s)
{
    debugPrint("Native device fixture: %s\n",s);
    uint32_t h=2166136261u;
    while(*s)h=(h^(uint8_t)*s++)*16777619u;
    xbox_device_receipt[14]=h;xbox_device_receipt[15]=0x4641494c;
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


// Allocation/reset boundary of the existing executor is isolated by this
// fixture; actual lifecycle, textures, run submission and pixels are native.
static void *verts;
static unsigned reset_count;
u8 modern_drawingEyes;
int modern_AllocVerts(void){verts=calloc(4096,64);return verts!=NULL;}
void modern_FreeVerts(void){free(verts);verts=NULL;}
void modern_ResetState(void){++reset_count;}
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
    ModernDraw d={.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_ALWAYS,
        .texture=UINT16_MAX,.scissor={0,0,640,480},.count=6};
    const float xy[6][2]={{0,0},{640,0},{0,480},{640,0},{640,480},{0,480}};
    ModernVert v[6]={0};
    for(unsigned i=0;i<6;++i){v[i].row=-1;v[i].tl=(D3DTLVERTEX){xy[i][0],xy[i][1],0.5f,1,color,0,0,0};}
    ModernRt rt={.sunGroup=-1};
    modern_Submit(v,6,&d,1,NULL,0,MODERN_LIGHT_ORIGINAL,&rt);
}
static void displayed(unsigned slot,u32 expected)
{
    u32 pitch=0;const uint32_t *p=xbox_NvReadPresented(&pitch);
    require(p&&pitch>=640*4,"display pointer");
    u32 c=*(const uint32_t*)((const uint8_t*)p+200*pitch+300*4);
    xbox_device_receipt[slot]=c;
    require(c==expected,"display color");
}
int main(void)
{
    xbox_device_receipt[0]=0x52534456;
    VideoDeviceList list={0};modern_EnumerateDevices(&list);
    require(list.count==1&&list.numModes[0]==2&&modern_SelectByName(&list,"nv2a")==0,"device enumeration");
    require(!modern_Init(1280,960,16,0,0,1,0),"refuse nonstock");
    require(modern_Init(640,440,16,20,20,1,0),"native device init");
    modern_TexInit();
    displayed(1,0xff000000);
    submit(0xffff0000);
    xbox_device_receipt[2]=lock_color(true,0xf800);
    shell_color(0x07e0);displayed(3,0xff00ff00);
    require(lock_color(false,0x07e0)==0x07e0,"authoritative CPU mirror");
    xbox_device_receipt[13]++;
    xbox_device_receipt[4]=lock_color(true,0xf800);
    modern_Flip();displayed(5,0xffff0000);
    require(lock_color(false,0xf800)==0xf800,"refresh front mirror after flip");
    xbox_device_receipt[13]++;
    xbox_device_receipt[6]=lock_color(true,0x07e0);
    submit(0xff0000ff);modern_Flip();displayed(7,0xff0000ff);
    xbox_device_receipt[8]=lock_color(true,0xf800);
    require(modern_SetMode(640,440,32,20,20,1),"change mode");
    displayed(9,0xff000000);
    submit(0xff123456);
    xbox_device_receipt[10]=lock_color(true,0x123456);
    modern_Flip();displayed(11,0xff123456);
    require(reset_count==2&&modern_SetGamma(1.3f),"reset and gamma");
    modern_TexFreeAll();modern_Shutdown();
    xbox_device_receipt[12]=1;xbox_device_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
