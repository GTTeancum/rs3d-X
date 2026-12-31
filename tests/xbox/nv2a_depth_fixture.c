// Native depth interpolation regression for the mission terrain/craft draw path.
// Synthetic screen-space vertices only; no title data, no gameplay bypass.
#include <windows.h>
#include "xbox/nv2a_draw.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
volatile uint32_t xbox_depth_receipt[12];
static void done(bool pass,unsigned stage)
{
    xbox_depth_receipt[10]=stage;
    xbox_depth_receipt[11]=pass?0x50415353:0x4641494c;
    for(;;)Sleep(1000);
}
static uint32_t pixel(unsigned x,unsigned y)
{
    uint32_t pitch=0;
    const uint32_t *p=xbox_NvReadBack(&pitch);
    if(!p||pitch!=640*4)done(false,1);
    return *(const uint32_t*)((const uint8_t*)p+y*pitch+x*4);
}
static bool equal(uint32_t a,uint32_t b){return (a&0xffffff)==(b&0xffffff);}
static void triangle(D3DTLVERTEX v[3],float x,float y,float width,float height,
                     const float z[3],const float rhw[3],uint32_t color)
{
    v[0]=(D3DTLVERTEX){x,y,z[0],rhw[0],color,0xff000000,0,0};
    v[1]=(D3DTLVERTEX){x+width,y,z[1],rhw[1],color,0xff000000,0,0};
    v[2]=(D3DTLVERTEX){x,y+height,z[2],rhw[2],color,0xff000000,0,0};
}
int main(void)
{
    xbox_depth_receipt[0]=0x52534450;
    if(!xbox_NvInit()||!xbox_NvBegin(0xff000000))done(false,2);
    XboxNvState state={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,
        .depth=XBOX_NV_DEPTH_LESS,.rgba_write_mask=15,.depth_write=true,
        .scissor={0,0,640,480},.clamp_u=true,.clamp_v=true};
    D3DTLVERTEX v[3];
    // The rasterizer must linearly interpolate already projected Z in
    // screen space, independently of perspective-correct texture W.
    const float z[3]={0.2f,0.8f,0.2f},w[3]={1.0f,0.01f,0.2f};
    const float mid[3]={0.5f,0.5f,0.5f},one[3]={1,1,1};
    triangle(v,64,64,512,352,z,w,0xffff0000);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,3);
    triangle(v,64,64,512,352,mid,one,0xff00ff00);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,4);
    xbox_depth_receipt[1]=pixel(96,96); // red z ~0.24, nearer
    xbox_depth_receipt[2]=pixel(400,96); // red z ~0.59, farther
    if(!equal(xbox_depth_receipt[1],0xffff0000)||!equal(xbox_depth_receipt[2],0xff00ff00))done(false,5);
    // High depth range and differing reciprocal W, as long-range scenery
    // meets a near actor. Clear only depth using the ordinary rectangle.
    const float zfar[3]={0.999f,0.999f,0.999f},farw[3]={0.0001f,0.0001f,0.0001f};
    const float znear[3]={0.995f,0.995f,0.995f},nearw[3]={0.001f,0.001f,0.001f};
    const float end[3]={1,1,1};
    state.depth=XBOX_NV_DEPTH_OFF;state.rgba_write_mask=0;
    triangle(v,64,64,512,352,end,one,0xff000000);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,6);
    state.depth=XBOX_NV_DEPTH_LESS;state.rgba_write_mask=15;
    triangle(v,64,64,512,352,zfar,farw,0xff0000ff);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,7);
    xbox_depth_receipt[3]=pixel(96,96);
    triangle(v,64,64,512,352,znear,nearw,0xffffff00);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,8);
    xbox_depth_receipt[4]=pixel(96,96);
    triangle(v,64,64,512,352,zfar,farw,0xff00ffff);
    if(!xbox_NvDrawTL(v,3,&state,NULL))done(false,9);
    xbox_depth_receipt[5]=pixel(96,96);
    if(!equal(xbox_depth_receipt[3],0xff0000ff)||!equal(xbox_depth_receipt[4],0xffffff00)||!equal(xbox_depth_receipt[5],0xffffff00))done(false,10);
    // Five full-size vertex-array runs exercise a complete four-slice
    // arena wrap without intervening readbacks. Every patch must survive.
    static D3DTLVERTEX queued[4095];
    static const uint32_t colors[5]={0xffff0000,0xff00ff00,0xff0000ff,0xffffff00,0xffff00ff};
    state.depth=XBOX_NV_DEPTH_OFF;state.depth_write=false;
    DWORD start=GetTickCount();
    for(unsigned i=0;i<5;++i){
        triangle(v,16.0f+110.0f*i,350.0f,64.0f,64.0f,mid,one,colors[i]);
        for(unsigned j=0;j<4095;j+=3)memcpy(queued+j,v,sizeof v);
        if(!xbox_NvDrawTL(queued,4095,&state,NULL))done(false,11);
    }
    unsigned mask=0;
    for(unsigned i=0;i<5;++i)if(equal(pixel(24+110*i,358),colors[i]))mask|=1u<<i;
    xbox_depth_receipt[6]=mask;
    xbox_depth_receipt[7]=GetTickCount()-start;
    if(mask!=31)done(false,12);
    // Distinguish correct RHW perspective interpolation from an inverted
    // homogeneous W or affine texture mapping. At (320,96), U is about
    // 0.012 with these reciprocal weights, versus ~0.98 if inverted.
    uint8_t data[64];
    for(unsigned i=0;i<16;++i){
        data[4*i]=0;data[4*i+1]=(i%4<2)?255:0;data[4*i+2]=(i%4<2)?0:255;data[4*i+3]=255;
    }
    XboxNvTexture tex={0};
    if(!xbox_NvTextureCreate(&tex,4,4,data,16))done(false,13);
    state.color=state.alpha=XBOX_NV_TEXTURE;
    triangle(v,64,64,512,352,mid,w,0xffffffff);
    v[1].tu=1.0f;v[2].tv=1.0f;
    if(!xbox_NvDrawTL(v,3,&state,&tex))done(false,14);
    xbox_depth_receipt[8]=pixel(320,96);
    if(!equal(xbox_depth_receipt[8],0xff00ff00))done(false,15);
    xbox_NvTextureDestroy(&tex);
    if(!xbox_NvPresent())done(false,16);
    done(true,17);
}
