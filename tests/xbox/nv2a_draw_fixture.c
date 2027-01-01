// Genuine NV2A raster diagnostic from synthetic XYZRHW vertices.
#include <windows.h>
#include <hal/debug.h>
#include <stdlib.h>
#include "xbox/nv2a_draw.h"
#include "xbox/modern_state.h"
#include "xbox/modern_clip.h"
#include "xbox/modern_submit.h"
#include <math.h>
#include <bgfx/c99/bgfx.h>
#include <string.h>

volatile uint32_t xbox_nv_receipt[32];

static void fail(const char *what)
{
    debugPrint("NV2A DRAW FAIL: %s\n", what);
    uint32_t hash=2166136261u;
    while (*what) hash=(hash^(uint8_t)*what++)*16777619u;
    xbox_nv_receipt[28]=hash;
    xbox_nv_receipt[27]=0x4641494c;
    for (;;) Sleep(1000);
}

static D3DTLVERTEX vertex(float x, float y, float z, uint32_t color, float u, float v)
{
    return (D3DTLVERTEX){x, y, z, 1.0f, color, 0xff000000, u, v};
}

static void tri(D3DTLVERTEX out[3], float z, uint32_t color)
{
    out[0] = vertex(64,64,z,color,0,0);
    out[1] = vertex(256,64,z,color,1,0);
    out[2] = vertex(64,256,z,color,0,1);
}

static uint32_t sample(unsigned x, unsigned y)
{
    uint32_t pitch;
    const uint32_t *fb = xbox_NvReadBack(&pitch);
    if (!fb || pitch < 640*4)
        fail("native framebuffer");
    return *(const volatile uint32_t*)((const uint8_t*)fb + y*pitch + x*4);
}

static bool close_color(uint32_t a, uint32_t expected, unsigned tolerance)
{
    for (unsigned shift=0; shift<24; shift+=8) {
        int d = (int)((a>>shift)&255) - (int)((expected>>shift)&255);
        if (d < -(int)tolerance || d > (int)tolerance)
            return false;
    }
    return true;
}

static void verify_draw_key(void)
{
    const uint64_t depths[]={BGFX_STATE_DEPTH_TEST_ALWAYS, BGFX_STATE_DEPTH_TEST_LESS,
        BGFX_STATE_DEPTH_TEST_LEQUAL};
    const uint64_t blends[]={0,
        BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA,BGFX_STATE_BLEND_INV_SRC_ALPHA),
        BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_ONE)};
    const uint64_t culls[]={0,BGFX_STATE_CULL_CW,BGFX_STATE_CULL_CCW};
    for (unsigned d=0;d<3;++d)
      for (unsigned b=0;b<3;++b)
        for (unsigned c=0;c<3;++c)
          for (unsigned mask=0;mask<16;++mask)
            for (unsigned depthwrite=0;depthwrite<2;++depthwrite) {
                ModernDraw k={0};
                k.state=depths[d]|blends[b]|culls[c]|mask|
                    (depthwrite?BGFX_STATE_WRITE_Z:0);
                k.texture=UINT16_MAX;
                k.scissor[0]=4;k.scissor[1]=3;k.scissor[2]=600;k.scissor[3]=460;
                XboxNvState state={0};
                if (!xbox_ModernState(&k,&state) || state.depth!=d ||
                    state.blend!=b || state.cull!=c || state.rgba_write_mask!=mask ||
                    state.depth_write!=depthwrite || memcmp(state.scissor,k.scissor,sizeof k.scissor))
                    fail("executor draw-key mapping");
            }
    ModernDraw key={.state=BGFX_STATE_DEPTH_TEST_ALWAYS,.texture=7,
        .sampler=BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP,
        .colorSource=2,.alphaSource=1,.dropAlpha0=1,.scissor={0,0,640,480}};
    XboxNvState state={0};
    if (!xbox_ModernState(&key,&state) || state.color!=XBOX_NV_MODULATE ||
        state.alpha!=XBOX_NV_TEXTURE || !state.clamp_u || state.clamp_v ||
        state.linear_filter || !state.alpha_test)
        fail("executor texture-key mapping");
    key.fog=1;key.fogColor=0x00112233;
    if (!xbox_ModernState(&key,&state)||!state.fog||state.fog_argb!=0xff332211)
        fail("executor fog key mapping");
    XboxNvState old=state;
    key.sampler=BGFX_SAMPLER_U_MIRROR;
    if (xbox_ModernState(&key,&state) || memcmp(&state,&old,sizeof state))
        fail("unsupported state must fail without mutation");
}

static void verify_clip_key(void)
{
    ModernDraw key={.clipSpace=1,.pixel={320,320,240,240},.depth={1.25f,1.0f},
        .fog=1,.fogZ={0.2f,255.0f}};
    ModernVert v[3]={0};
    for (unsigned i=0;i<3;++i){v[i].row=-1;v[i].tl=vertex(i==0?-1:1,i==2?1:-1,0.4f,0xff80a0c0,0.25f,0.75f);v[i].tl.rhw=2;}
    D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];
    uint32_t n=99;
    if(!xbox_ModernClipTriangle(&key,v,out,&n)||n!=3 ||
       fabsf(out[0].sx-160)>0.001f || fabsf(out[0].sy-120)>0.001f ||
       fabsf(out[0].sz-0.625f)>0.00001f||out[0].rhw!=0.5f ||
       out[0].color!=0xff80a0c0||(out[0].specular>>24)!=204)
        fail("executor original homogeneous projection");
    v[0].tl.sx=-3;
    if(!xbox_ModernClipTriangle(&key,v,out,&n)||n!=6)
        fail("executor left plane triangle clip");
    for(unsigned i=0;i<n;++i)
        if(out[i].sx<0||out[i].sx>640||out[i].sy<0||out[i].sy>480)
            fail("executor clipped screen bounds");
    for(unsigned i=0;i<3;++i)v[i].tl.sx=-5;
    if(!xbox_ModernClipTriangle(&key,v,out,&n)||n)
        fail("executor fully clipped triangle");
    v[0].tl.sx=0;v[0].tl.sy=0;v[0].tl.rhw=0.5f;
    v[1].tl.sx=1;v[2].tl.sx=-1;
    if(!xbox_ModernClipTriangle(&key,v,out,&n)||n!=6)
        fail("executor near plane triangle clip");
    unsigned on_near=0;
    for(unsigned i=0;i<n;++i){if(out[i].sz<0.00001f)++on_near; if(out[i].sz<0||out[i].sz>1)fail("executor clipped depth bounds");}
    if(!on_near)fail("executor real near edges");
    key.clipSpace=0;v[0].tl.rhw=1;
    if(!xbox_ModernClipTriangle(&key,v,out,&n)||n!=3||memcmp(&out[0],&v[0].tl,sizeof out[0]))
        fail("executor preprojected path preserves TL ABI");
    n=123;v[0].row=0;
    if(xbox_ModernClipTriangle(&key,v,out,&n)||n!=123)
        fail("executor unsupported light row refusal");
}

static const XboxNvTexture *fixture_resolve(uint16_t tex,void *context)
{
    return tex==7?(const XboxNvTexture*)context:NULL;
}

static void verify_submit(const XboxNvTexture *texture)
{
    ModernDraw draws[3]={0};
    ModernVert verts[9]={0};
    const uint64_t write=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_ALWAYS;
    for(unsigned i=0;i<3;++i){
        draws[i].state=write;draws[i].texture=UINT16_MAX;draws[i].first=i*3;draws[i].count=3;
        draws[i].scissor[2]=640;draws[i].scissor[3]=480;
    }
    draws[0].clipSpace=draws[2].clipSpace=1;
    draws[0].pixel[0]=draws[2].pixel[0]=320;
    draws[0].pixel[1]=draws[2].pixel[1]=320;
    draws[0].pixel[2]=draws[2].pixel[2]=240;
    draws[0].pixel[3]=draws[2].pixel[3]=240;
    for(unsigned i=0;i<9;++i)verts[i].row=-1;
    verts[0].tl=vertex(-0.8f,-0.8f,0.5f,0xffffff00,0,0);
    verts[1].tl=vertex(-0.2f,-0.8f,0.5f,0xffffff00,0,0);
    verts[2].tl=vertex(-0.8f,-0.2f,0.5f,0xffffff00,0,0);
    draws[1].texture=7;draws[1].colorSource=draws[1].alphaSource=1;
    draws[1].sampler=BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP;
    verts[3].tl=vertex(320,64,0.5f,0xffffffff,0,0);
    verts[4].tl=vertex(576,64,0.5f,0xffffffff,1,0);
    verts[5].tl=vertex(320,256,0.5f,0xffffffff,0,1);
    for(unsigned i=6;i<9;++i)verts[i].tl=vertex(3,3,0.5f,0xff0000ff,0,0);
    XboxModernSubmitStats stats={0};
    if(!xbox_ModernSubmitDraws(verts,9,draws,3,fixture_resolve,(void*)texture,&stats)||
       stats.inputTriangles!=3||stats.outputTriangles!=2||stats.clippedAway!=1||
       stats.packets!=2||stats.textureBinds!=1)
        fail("original executor draw-run submission");
    xbox_nv_receipt[29]=sample(96,96);
    xbox_nv_receipt[30]=sample(360,112);
    if(!close_color(xbox_nv_receipt[29],0xffffff00,4)||
       !close_color(xbox_nv_receipt[30],0x8000ff00,4)||
       ((xbox_nv_receipt[30]>>24)&255)<124||((xbox_nv_receipt[30]>>24)&255)>132)
        fail("original executor actual guest pixels");
    XboxModernSubmitStats previous=stats;
    draws[1].first=4;
    if(xbox_ModernSubmitDraws(verts,9,draws,3,fixture_resolve,(void*)texture,&stats)||
       memcmp(&previous,&stats,sizeof stats))
        fail("executor refuses non-contiguous runs before GPU");
    xbox_nv_receipt[31]=1;
}

// Both sides of the 128-dword submit budget: actual visible first/last
// triangles with degenerate interior triangles; no donor geometry.
static D3DTLVERTEX long_draw[4095];
static void marker(D3DTLVERTEX *v,float x,float y,uint32_t color)
{
    v[0]=vertex(x,y,0.5f,color,0,0);
    v[1]=vertex(x+48,y,0.5f,color,1,0);
    v[2]=vertex(x,y+48,0.5f,color,0,1);
}
static void long_markers(unsigned n,float y,uint32_t first,uint32_t last)
{
    for(unsigned i=0;i<n;++i)long_draw[i]=vertex(0,0,0.5f,0xffffffff,0,0);
    marker(long_draw,32,y,first);
    marker(long_draw+n-3,128,y,last);
}
static void verify_draw_commit_boundaries(void)
{
    if(!xbox_NvBegin(0xff000000))fail("third begin");
    uint8_t rgba[3*5*4];
    memset(rgba,255,sizeof rgba);
    XboxNvTexture linear={0};
    if(!xbox_NvTextureCreate(&linear,3,5,rgba,12)||linear.swizzled)fail("linear texture");
    XboxNvState state={.color=XBOX_NV_MODULATE,.alpha=XBOX_NV_TEXTURE,
        .rgba_write_mask=15,.clamp_u=true,.clamp_v=true,.scissor={0,0,640,480}};
    long_markers(3000,32,0xffff0000,0xff00ff00);
    if(!xbox_NvDrawTL(long_draw,3000,&state,&linear))fail("budget first draw");
    if(sample(40,40)!=0xffff0000||sample(136,40)!=0xff00ff00)fail("budget markers");
    xbox_nv_receipt[29]=sample(136,40);
    // No skipped/reordered texture binding even after an update.
    for(unsigned i=0;i<15;++i){rgba[4*i]=0;rgba[4*i+1]=0;}
    if(!xbox_NvTextureUpdate(&linear,0,0,3,5,rgba,12))fail("linear update");
    long_markers(4095,112,0xffffffff,0xffffffff);
    if(!xbox_NvDrawTL(long_draw,4095,&state,&linear))fail("budget split draw");
    if(sample(40,120)!=0xff0000ff||sample(136,120)!=0xff0000ff)fail("budget split markers");
    xbox_nv_receipt[30]=sample(136,120);
    state.color=state.alpha=XBOX_NV_VERTEX;
    marker(long_draw,32,192,0xffffff00);
    if(!xbox_NvDrawTL(long_draw,3,&state,NULL)||sample(40,200)!=0xffffff00)
        fail("budget short draw");
    uint32_t pitch=0;const uint32_t *fb=xbox_NvReadBack(&pitch);
    if(!fb||pitch!=640*4)fail("budget full frame");
    uint32_t h=2166136261u;
    for(unsigned y=0;y<480;++y)for(unsigned x=0;x<640;++x)
        h=(h^fb[y*pitch/4+x])*16777619u;
    xbox_nv_receipt[31]=h;
    xbox_NvTextureDestroy(&linear);
    if(!xbox_NvPresent())fail("budget present");
}

int main(void)
{
    xbox_nv_receipt[0] = 0x52534e56; // RSNV, real guest entry
    verify_draw_key();
    verify_clip_key();
    if (!xbox_NvInit() || !xbox_NvBegin(0xff000000))
        fail("real NV2A begin");
    D3DTLVERTEX v[3];
    XboxNvState state = {.color=XBOX_NV_VERTEX, .alpha=XBOX_NV_VERTEX,
        .depth=XBOX_NV_DEPTH_LESS, .blend=XBOX_NV_BLEND_OFF, .cull=XBOX_NV_CULL_OFF,
        .rgba_write_mask=15, .depth_write=true, .linear_filter=false,
        .clamp_u=true, .clamp_v=true, .scissor={0,0,640,480}};
    tri(v,0.2f,0xffff0000);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("red triangle submit");
    xbox_nv_receipt[1] = sample(96,96);
    if (!close_color(xbox_nv_receipt[1],0xffff0000,2))
        fail("red raster");
    xbox_nv_receipt[2] = sample(400,350);
    if (!close_color(xbox_nv_receipt[2],0xff000000,2))
        fail("background");
    tri(v,0.8f,0xff0000ff);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("far blue triangle submit");
    xbox_nv_receipt[3] = sample(96,96);
    if (!close_color(xbox_nv_receipt[3],0xffff0000,2))
        fail("depth ordering");
    state.depth = XBOX_NV_DEPTH_OFF;
    state.depth_write = false;
    state.blend = XBOX_NV_BLEND_ALPHA;
    tri(v,0.2f,0x8000ff00);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("alpha triangle submit");
    xbox_nv_receipt[4] = sample(96,96);
    if (!close_color(xbox_nv_receipt[4],0xff7f8000,4))
        fail("alpha equation");

    uint8_t data[4*4*4];
    for (unsigned i=0;i<16;++i) {
        data[i*4]=0; data[i*4+1]=(i%4<2)?255:0;
        data[i*4+2]=(i%4<2)?0:255; data[i*4+3]=255;
    }
    XboxNvTexture texture={0};
    if (!xbox_NvTextureCreate(&texture,4,4,data,16))
        fail("texture upload");
    D3DTLVERTEX quad[6] = {
        vertex(320,64,0.5f,0xffffffff,0,0),
        vertex(576,64,0.5f,0xffffffff,1,0),
        vertex(320,256,0.5f,0xffffffff,0,1),
        vertex(576,64,0.5f,0xffffffff,1,0),
        vertex(576,256,0.5f,0xffffffff,1,1),
        vertex(320,256,0.5f,0xffffffff,0,1)
    };
    state.color=state.alpha=XBOX_NV_TEXTURE; state.blend=XBOX_NV_BLEND_OFF;
    if (!xbox_NvDrawTL(quad,6,&state,&texture))
        fail("textured quad submit");
    xbox_nv_receipt[5]=sample(360,112);
    xbox_nv_receipt[6]=sample(536,112);
    if (!close_color(xbox_nv_receipt[5],0xff00ff00,4) ||
        !close_color(xbox_nv_receipt[6],0xff0000ff,4))
        fail("texture sampling");
    for (unsigned i=0;i<6;++i) {
        quad[i].sy += 200;
        quad[i].color=0xff808080;
    }
    state.color=state.alpha=XBOX_NV_MODULATE;
    if (!xbox_NvDrawTL(quad,6,&state,&texture))
        fail("texture modulation submit");
    xbox_nv_receipt[7]=sample(360,312);
    xbox_nv_receipt[8]=sample(536,312);
    if (!close_color(xbox_nv_receipt[7],0xff008000,4) ||
        !close_color(xbox_nv_receipt[8],0xff000080,4))
        fail("texture modulation");
    if (!xbox_NvPresent())
        fail("first native present");
    xbox_nv_receipt[9]=1;

    // Actual state tests on a fresh frame. The original HAL requires
    // rectangular scissoring, culling, depth-only and additive writes.
    if (!xbox_NvBegin(0xff000000))
        fail("second begin");
    state.color=state.alpha=XBOX_NV_VERTEX;
    state.blend=XBOX_NV_BLEND_OFF;
    state.scissor[0]=64; state.scissor[1]=64; state.scissor[2]=32; state.scissor[3]=32;
    tri(v,0.2f,0xffff0000);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("scissor draw");
    xbox_nv_receipt[10]=sample(80,80);
    xbox_nv_receipt[11]=sample(112,80);
    if (!close_color(xbox_nv_receipt[10],0xffff0000,2) ||
        !close_color(xbox_nv_receipt[11],0xff000000,2))
        fail("native scissor");
    state.scissor[0]=state.scissor[1]=0;state.scissor[2]=640;state.scissor[3]=480;
    state.cull=XBOX_NV_CULL_CW;
    tri(v,0.2f,0xff00ff00);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("cull draw");
    xbox_nv_receipt[12]=sample(112,80);
    if (!close_color(xbox_nv_receipt[12],0xff000000,2))
        fail("native clockwise cull");
    state.cull=XBOX_NV_CULL_OFF;
    state.rgba_write_mask=1;
    tri(v,0.2f,0xffffffff);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("mask draw");
    xbox_nv_receipt[13]=sample(112,80);
    if (!close_color(xbox_nv_receipt[13],0xffff0000,2))
        fail("native color mask");
    state.rgba_write_mask=15; state.alpha_test=true;
    tri(v,0.2f,0x000000ff);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("alpha test draw");
    xbox_nv_receipt[14]=sample(112,80);
    if (!close_color(xbox_nv_receipt[14],0xffff0000,2))
        fail("native alpha test");
    state.alpha_test=false; state.blend=XBOX_NV_BLEND_ADD;
    tri(v,0.2f,0x40000080);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("additive draw");
    xbox_nv_receipt[15]=sample(112,80);
    if (!close_color(xbox_nv_receipt[15],0xffff0080,3))
        fail("native additive one-one");
    state.blend=XBOX_NV_BLEND_OFF; state.depth_write=true; state.rgba_write_mask=0;
    tri(v,0.1f,0xff00ff00);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("depth-only draw");
    state.depth_write=false; state.depth=XBOX_NV_DEPTH_LESS; state.rgba_write_mask=15;
    tri(v,0.8f,0xff00ff00);
    if (!xbox_NvDrawTL(v,3,&state,NULL))
        fail("far after depth-only");
    xbox_nv_receipt[16]=sample(112,80);
    if (!close_color(xbox_nv_receipt[16],0xffff0080,3))
        fail("native depth-only color preservation");

    state.depth=XBOX_NV_DEPTH_OFF; state.color=state.alpha=XBOX_NV_TEXTURE;
    state.clamp_u=false;
    for (unsigned i=0;i<6;++i) {
        quad[i].sy-=200;
        quad[i].tu*=2;
        quad[i].color=0xffffffff;
    }
    if (!xbox_NvDrawTL(quad,6,&state,&texture))
        fail("power of two repeat draw");
    xbox_nv_receipt[17]=sample(360,112);
    xbox_nv_receipt[18]=sample(488,112);
    xbox_nv_receipt[19]=sample(440,112);
    if (!close_color(xbox_nv_receipt[17],0xff00ff00,4) ||
        !close_color(xbox_nv_receipt[18],0xff00ff00,4) ||
        !close_color(xbox_nv_receipt[19],0xff0000ff,4))
        fail("native swizzled repeat");

    for (unsigned i=0;i<16;++i) {
        data[i*4]=0; data[i*4+1]=255; data[i*4+2]=0; data[i*4+3]=128;
    }
    if (!xbox_NvTextureUpdate(&texture,0,0,4,4,data,16))
        fail("native texture update");
    for (unsigned i=0;i<6;++i) {
        quad[i].tu*=0.5f;
        quad[i].sy+=200;
        quad[i].color=0x00808080;
    }
    state.color=XBOX_NV_MODULATE; state.alpha=XBOX_NV_TEXTURE;
    state.clamp_u=true; state.blend=XBOX_NV_BLEND_ALPHA;
    if (!xbox_NvDrawTL(quad,6,&state,&texture))
        fail("mixed color alpha draw");
    xbox_nv_receipt[20]=sample(360,312);
    if (!close_color(xbox_nv_receipt[20],0xff004000,4))
        fail("native independent color alpha");
    // Exact fog RGB interpolation, including both endpoints and a midpoint.
    state.color=state.alpha=XBOX_NV_VERTEX;
    state.blend=XBOX_NV_BLEND_OFF; state.fog=true; state.fog_argb=0xff0000ff;
    tri(v,0.2f,0xffff0000);
    for(unsigned i=0;i<3;++i) v[i].specular=0;
    if(!xbox_NvDrawTL(v,3,&state,NULL)) fail("fog zero submit");
    xbox_nv_receipt[23]=sample(112,80);
    if(!close_color(xbox_nv_receipt[23],0xff0000ff,4)) fail("fog zero RGB");
    for(unsigned i=0;i<3;++i) v[i].specular=0xff000000;
    if(!xbox_NvDrawTL(v,3,&state,NULL)) fail("fog one submit");
    xbox_nv_receipt[24]=sample(112,80);
    if(!close_color(xbox_nv_receipt[24],0xffff0000,4)) fail("fog one RGB");
    for(unsigned i=0;i<3;++i) v[i].specular=0x80000000;
    if(!xbox_NvDrawTL(v,3,&state,NULL)) fail("fog midpoint submit");
    xbox_nv_receipt[25]=sample(112,80);
    if(!close_color(xbox_nv_receipt[25],0xff80007f,5)) fail("fog midpoint RGB");
    state.color=XBOX_NV_MODULATE;state.alpha=XBOX_NV_TEXTURE;
    for(unsigned i=0;i<6;++i) quad[i].specular=0x80000000;
    if(!xbox_NvDrawTL(quad,6,&state,&texture)) fail("fog mixed texture submit");
    xbox_nv_receipt[26]=sample(360,312);
    if(!close_color(xbox_nv_receipt[26],0x8000407f,5) ||
        ((xbox_nv_receipt[26]>>24)&255)<124 || ((xbox_nv_receipt[26]>>24)&255)>132)
        fail("fog modifies RGB only");
    state.fog=false;
    verify_submit(&texture);
    xbox_NvTextureDestroy(&texture);
    xbox_nv_receipt[21]=1;
    if (!xbox_NvPresent())fail("native present");
    verify_draw_commit_boundaries();
    if (!xbox_NvShutdown())fail("native shutdown");
    xbox_nv_receipt[22]=1;
    xbox_nv_receipt[27]=0x50415353;
    for (;;) Sleep(1000);
}
