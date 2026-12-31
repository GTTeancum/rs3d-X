// Isolate native far-plane/depth-clear behavior in genuine Xbox raster output.
#include <windows.h>
#include <pbkit/pbkit.h>
#include "xbox/nv2a_draw.h"
#include <stdint.h>
#include <stdbool.h>
volatile uint32_t xbox_boundary_receipt[20];
static void stop(unsigned stage){xbox_boundary_receipt[18]=stage;xbox_boundary_receipt[19]=0x444f4e45;for(;;)Sleep(1000);}
static void control(uint32_t value)
{
    // Explicitly reproduce pbkit's prior W-depth target setup even after
    // the production adapter has been corrected to screen-space Z.
    uint32_t *p=pb_begin();
    p=pb_push1(p,NV097_SET_CONTROL0,NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE|
        NV097_SET_CONTROL0_TEXTURE_PERSPECTIVE_ENABLE|NV097_SET_CONTROL0_Z_PERSPECTIVE_ENABLE);
    p=pb_push1(p,NV097_SET_ZMIN_MAX_CONTROL,value);pb_end(p);
}
static uint32_t pixel(unsigned x,unsigned y)
{
    uint32_t pitch=0;const uint32_t *p=xbox_NvReadBack(&pitch);
    if(!p||pitch!=640*4)stop(99);
    return *(const uint32_t*)((const uint8_t*)p+y*pitch+x*4);
}
static void draw(float x,float z,float rhw,uint32_t color,bool test,bool write,bool color_write)
{
    D3DTLVERTEX v[3]={
        {x,64,z,rhw,color,0xff000000,0,0},
        {x+128,64,z,rhw,color,0xff000000,0,0},
        {x,192,z,rhw,color,0xff000000,0,0}};
    XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,
        .depth=test?XBOX_NV_DEPTH_LESS:XBOX_NV_DEPTH_OFF,
        .rgba_write_mask=color_write?15:0,.depth_write=write,
        .clamp_u=true,.clamp_v=true,.scissor={0,0,640,480}};
    if(!xbox_NvDrawTL(v,3,&s,NULL))stop(98);
}
static void boundary(unsigned at,uint32_t zcontrol)
{
    if(!xbox_NvBegin(0xff000000))stop(97);
    control(zcontrol);
    // Far depth-only rectangle surrogate: write Z=1 using ALWAYS, then
    // a regular nearer Z=0.5 with LESS, all reciprocal W=1.
    draw(16,0.2f,1,0xffff0000,true,true,true);
    draw(16,1.0f,1,0xff000000,false,true,false);
    draw(16,0.5f,1,0xff00ff00,true,true,true);
    xbox_boundary_receipt[at]=pixel(32,80);
    // Exact Z=1 color-only with depth disabled, distinguishes far clipping.
    draw(160,1.0f,1,0xff0000ff,false,false,true);
    xbox_boundary_receipt[at+1]=pixel(176,80);
    // Depth just inside far plane with three realistic W ranges.
    draw(304,0.999f,1,0xffffff00,true,true,true);
    xbox_boundary_receipt[at+2]=pixel(320,80);
    draw(448,0.999f,0.0001f,0xff00ffff,true,true,true);
    xbox_boundary_receipt[at+3]=pixel(464,80);
    // Compare 0.999999 rather than exact far on a separate patch.
    draw(16,0.2f,1,0xffff0000,false,true,true);
    draw(16,0.999999f,1,0xff000000,false,true,false);
    draw(16,0.5f,1,0xff00ff00,true,true,true);
    xbox_boundary_receipt[at+4]=pixel(32,80);
    if(!xbox_NvPresent())stop(96);
}
int main(void)
{
    xbox_boundary_receipt[0]=0x52534244;
    if(!xbox_NvInit())stop(95);
    boundary(1,NV097_SET_ZMIN_MAX_CONTROL_CULL_NEAR_FAR);
    boundary(6,NV097_SET_ZMIN_MAX_CONTROL_ZCLAMP_CLAMP|
               NV097_SET_ZMIN_MAX_CONTROL_CULL_IGNORE_W);
    boundary(11,NV097_SET_ZMIN_MAX_CONTROL_CULL_IGNORE_W|
                NV097_SET_ZMIN_MAX_CONTROL_CULL_NEAR_FAR);
    stop(3);
}
