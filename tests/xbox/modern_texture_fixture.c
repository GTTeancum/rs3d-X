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

volatile uint32_t xbox_tex_receipt[16];
static void fail(const char *s)
{
    debugPrint("Original texture fixture: %s\n",s);
    uint32_t h=2166136261u;
    while(*s)h=(h^(uint8_t)*s++)*16777619u;
    xbox_tex_receipt[14]=h;xbox_tex_receipt[15]=0x4641494c;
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

static const XboxNvTexture *resolve(uint16_t tex,void *context)
{
    (void)context;return xbox_BgfxTexture(modern_TexBind(tex));
}
static void quad(u16 id,float top)
{
    ModernTexScale scale;u16 flags;
    if(!modern_TexInfo(id,&flags,&scale))fail("original texture info");
    ModernDraw draw={.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_ALWAYS,
        .sampler=BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP,
        .texture=id,.colorSource=1,.alphaSource=1,.scissor={0,0,640,480},.count=6};
    const float xy[6][2]={{64,0},{576,0},{64,96},{576,0},{576,96},{64,96}};
    const float uv[6][2]={{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
    ModernVert v[6]={0};
    for(unsigned i=0;i<6;++i){
        v[i].row=-1;
        v[i].tl=(D3DTLVERTEX){xy[i][0],top+xy[i][1],0.5f,1.0f,0xffffffff,0xff000000,
            (scale.uBias+uv[i][0])*scale.uScale,(scale.vBias+uv[i][1])*scale.vScale};
    }
    XboxModernSubmitStats stats;
    if(!xbox_ModernSubmitDraws(v,6,&draw,1,resolve,NULL,&stats)||
        stats.inputTriangles!=2||stats.outputTriangles!=2||stats.textureBinds!=1)
        fail("original texture draw run");
}

static uint32_t pixel(unsigned x,unsigned y)
{
    uint32_t pitch;const uint32_t *fb=xbox_NvReadBack(&pitch);
    if(!fb||pitch<640*4)fail("native pixel readback");
    return *(const volatile uint32_t*)((const uint8_t*)fb+y*pitch+x*4);
}
static void exact(unsigned slot,unsigned x,unsigned y,uint32_t expected)
{
    uint32_t p=pixel(x,y);xbox_tex_receipt[slot]=p;
    for(unsigned i=0;i<32;i+=8){
        int d=(int)((p>>i)&255)-(int)((expected>>i)&255);
        if(d<-3||d>3)fail("actual original texture color");
    }
}

#if defined(RS3D_TEST_FRESH_TEXTURE_ORDER)
#include "tests/xbox/fresh_texture_order_fixture.h"
#endif

int main(void)
{
    xbox_tex_receipt[0]=0x52535458;
    if(!xbox_NvInit()||!xbox_NvBegin(0xff000000))fail("native texture fixture init");
    modern_TexInit();
    static u8 rgba[16*16*4],pal[256*3],idx[16*16];
    for(unsigned i=0;i<16*16;++i){rgba[i*4]=i%16<8?255:0;rgba[i*4+1]=0;rgba[i*4+2]=i%16<8?0:255;rgba[i*4+3]=128;}
    u8 *mip[]={rgba};
    u16 id=modern_TexCreate(UINT16_MAX,mip,NULL,16,16,HALTEX_RGBA32|HALTEXF_ALPHA|HALTEXF_SINGLELEVEL,1,0,NULL);
    if(id==UINT16_MAX)fail("original RGBA32 converter");
    quad(id,24);exact(1,96,60,0x80ff0000);exact(2,544,60,0x800000ff);
    // Original animated-texture ConvertFrame and Unlock provide changed RGBA bytes.
    HalTexLock lock={0};modern_TexLock(id,&lock);
    if(lock.bufferSize!=sizeof rgba)fail("original frame lock length");
    for(unsigned i=0;i<16*16;++i){rgba[i*4]=0;rgba[i*4+1]=255;rgba[i*4+2]=0;rgba[i*4+3]=64;}
    u8 *storage=malloc(lock.bufferSize);
    if(!storage)fail("frame storage");
    modern_TexConvertFrame(&lock,storage,id,mip,NULL,NULL);
    modern_TexUnlock(&lock,storage);free(storage);
    quad(id,132);exact(3,96,168,0x4000ff00);exact(4,544,168,0x4000ff00);

    // Original palette path and negative rotation of entries 1 and 2.
    pal[3]=255;pal[7]=255;
    for(unsigned i=0;i<16*16;++i)idx[i]=i%16<8?1:2;
    u8 *imip[]={idx};
    u16 indexed=modern_TexCreate(UINT16_MAX,imip,pal,16,16,HALTEX_CI8|HALTEXF_SINGLELEVEL,1,0,NULL);
    if(indexed==UINT16_MAX||modern_TexGetPalette(indexed)!=indexed)fail("original palette texture");
    quad(indexed,240);exact(5,96,276,0xffff0000);exact(6,544,276,0xff00ff00);
    if(!modern_TexRotatePalette(indexed,1,2,-1))fail("original palette rotate");
    quad(indexed,348);exact(7,96,384,0xff00ff00);exact(8,544,384,0xffff0000);

#if defined(RS3D_TEST_FRESH_TEXTURE_ORDER)
    check_texture_submission_order();
#endif
    uint16_t h1=modern_TexBind(id),h2=modern_TexBind(indexed);
    modern_TexFreeAll();modern_TexDestroyPending();
    if(xbox_BgfxTexture(h1)||xbox_BgfxTexture(h2))fail("actual native texture release");
    xbox_tex_receipt[9]=1;
    if(!xbox_NvPresent())fail("actual texture frame present");
#if defined(RS3D_TEST_FRESH_TEXTURE_ORDER)
    uint32_t pitch=0;const uint32_t *fb=xbox_NvReadPresented(&pitch);
    verify_order_pixels(fb,pitch,1);
#endif
    if(!xbox_NvShutdown())fail("actual texture frame shutdown");
    xbox_tex_receipt[10]=1;xbox_tex_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
