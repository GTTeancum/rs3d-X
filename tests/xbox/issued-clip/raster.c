// Native NV2A: compare the real complete public validation path and the
// real one-use private clip path on every current and submitted pixel.
#include <windows.h>
#include <bgfx/c99/bgfx.h>
#include <string.h>
#include "xbox/modern_submit.h"
#include "xbox/modern_clip.h"
#include "xbox/issued_clip_internal.h"
#ifndef XBOX_ISSUED_CLIP
#error This fixture requires the actual active private receiver configuration
#endif
#include "xbox/float_bits.h"
enum{P=640*480,N=4110};
static ModernVert in[N];static ModernDraw draw[3];static uint32_t gold[P];
static XboxNvTexture texture;static unsigned scenario,resolves;
volatile uint32_t xbox_issued_raster[16],xbox_issued_failure[8];
extern bool xbox_ModernSubmitReference(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
static void need(bool b,unsigned line){if(b)return;
    xbox_issued_failure[0]=line;xbox_issued_failure[1]=scenario;xbox_issued_raster[14]=line;xbox_issued_raster[15]=0x4641494c;
    for(;;)Sleep(1000);
}
#define MUST(x) need(!!(x),__LINE__)
static void put(float *v,uint32_t n){memcpy(v,&n,4);}
static void outside(void){uint32_t n=71;MUST(!xbox_ModernTakeIssuedClip(&n)&&!n);MUST(!xbox_NvDrawIssuedClip(NULL,NULL));++xbox_issued_raster[10];}
static const XboxNvTexture *resolve(uint16_t id,void*ctx){
    MUST(id==3&&ctx==&texture);outside();++resolves;
    if(scenario==6)put(&in[0].tl.sx,0x7f800001u);
    return &texture;
}
static ModernDraw state(unsigned first,unsigned n,bool world){
    ModernDraw d={0};d.first=first;d.count=n;d.clipSpace=world;d.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;
    d.scissor[2]=640;d.scissor[3]=480;d.pixel[0]=d.pixel[1]=320;d.pixel[2]=d.pixel[3]=240;
    return d;
}
static void prep(unsigned c,unsigned*n,unsigned*dc){
    scenario=c;resolves=0;*dc=1;*n=c==3?N:c==2?12:6;draw[0]=state(0,*n,c==1||c==4);
    if(c==2){*dc=3;draw[0]=state(0,3,false);draw[1]=state(3,6,true);draw[2]=state(9,3,false);}
    if(c==2||c==6){unsigned i=c==2?1:0;draw[i].texture=3;draw[i].colorSource=XBOX_NV_MODULATE;
        draw[i].sampler=BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|BGFX_SAMPLER_POINT;}
    for(unsigned i=0;i<*n;++i){
        unsigned tri=i/3,corner=i%3;bool world=c==1||c==4||(c==2&&i>=3&&i<9);
        float x,y;
        if(world){
            x=corner==0?(tri%2||c==4?-2.0f:-0.65f):corner==1?0.8f:-0.15f;
            y=corner==2?0.63f:-0.4f;
        }else if(c==3){x=(float)(1+(tri*19)%628)+(corner==1?8:0);y=(float)(1+(tri*73)%468)+(corner==2?8:0);}
        else {x=32.0f+(tri%3)*72+(corner==1?171:0);y=53.0f+(tri%5)*33+(corner==2?127:0);}
        in[i]=(ModernVert){0};in[i].row=-1;in[i].tl=(D3DTLVERTEX){x,y,0.375f,1.0f,
             0xff000000u|((37+tri*61+corner*23)&255u)<<16|((185+tri*27)&255u)<<8|((101+corner*51)&255u),
             0xff000000u,corner?0.9f:0.1f,corner==2?0.9f:0.1f};
        if(c==4)put(&in[i].tl.tu,corner?0x7f7fffffu:0xff7fffffu);
        // Also keep one ordinary visible triangle. We compare edge-depth
        // rasterization exactly, not assume a particular near-plane coverage.
        if(c==5&&tri==0)put(&in[i].tl.sz,corner?1u:0x80000000u);
    }
    if(c==4){D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];uint32_t m=0;
        MUST(xbox_ModernClipTriangle(draw,in,out,&m)&&m>=3);unsigned bad=0;
        for(unsigned j=0;j<m;++j)bad+=!xbox_Finite32(out[j].tu);
        MUST(bad);++xbox_issued_raster[9];}
}
static void compare(unsigned pass,bool current,uint32_t background,bool expect_draw){
    uint32_t pitch=0;const uint32_t *p=current?xbox_NvReadBack(&pitch):xbox_NvReadPresented(&pitch);
    MUST(p&&pitch==640*4);unsigned changed=0;
    for(unsigned i=0;i<P;++i){
        uint32_t color=p[i];changed+=color!=background;
        if(!pass&&current)gold[i]=color;
        else if(color!=gold[i]){xbox_issued_failure[2]=i;xbox_issued_failure[3]=gold[i];xbox_issued_failure[4]=color;
                                  xbox_issued_failure[5]=(pass<<1)|current;MUST(false);}
    }
    MUST(expect_draw?changed>100:changed==0);xbox_issued_raster[current?3:4]+=P;
    if(pass&&current)xbox_issued_raster[5]+=changed;
}
int main(void){
    xbox_issued_raster[0]=0x43535254;
    const uint8_t texels[16]={255,32,64,255,64,255,32,255,32,64,255,255,255,255,255,255};
    MUST(xbox_NvInit());MUST(xbox_NvTextureCreate(&texture,2,2,texels,8));outside();
    for(unsigned c=0;c<7;++c){
        XboxModernSubmitStats ref={0};unsigned re=0;
        for(unsigned pass=0;pass<2;++pass){
            unsigned n,dc;prep(c,&n,&dc);const bool ok_expected=c!=4&&c!=6;uint32_t bg=0xff09172bu+c;
            MUST(xbox_NvBegin(bg));XboxModernSubmitStats s,untouched;memset(&s,0x65,sizeof s);untouched=s;outside();
            bool ok=pass?xbox_ModernSubmitDraws(in,n,draw,dc,resolve,&texture,&s):
                         xbox_ModernSubmitReference(in,n,draw,dc,resolve,&texture,&s);
            MUST(ok==ok_expected);if(!ok)MUST(!memcmp(&s,&untouched,sizeof s));outside();
            if(!pass){ref=s;re=resolves;}else{MUST(!memcmp(&s,&ref,sizeof s)&&re==resolves);
                if(ok){xbox_issued_raster[6]+=s.packets;xbox_issued_raster[7]+=s.outputTriangles;
                       if(c==3)MUST(s.packets>=2);}
                else ++xbox_issued_raster[8];}
            // Public raw path must reject nonfinite X even if this immediately
            // follows a valid issued batch. No effects are allowed on rejection.
            XboxNvState st={.rgba_write_mask=15,.scissor={0,0,640,480}};
            D3DTLVERTEX raw[3]={{52,52,.5f,1,0xffffffff,0,0,0},{350,52,.5f,1,0xffffffff,0,0,0},
                                 {52,300,.5f,1,0xffffffff,0,0,0}};put(&raw[0].sx,0x7f800001u);
            MUST(!xbox_NvDrawTL(raw,3,&st,NULL));++xbox_issued_raster[11];
            compare(pass,true,bg,ok_expected);MUST(xbox_NvPresent());compare(pass,false,bg,ok_expected);
            ++xbox_issued_raster[2];
        }
        ++xbox_issued_raster[1];
    }
    xbox_NvTextureDestroy(&texture);MUST(xbox_NvShutdown());
    MUST(xbox_issued_raster[1]==7&&xbox_issued_raster[2]==14&&xbox_issued_raster[3]==14*P&&
         xbox_issued_raster[4]==14*P&&xbox_issued_raster[5]>500&&xbox_issued_raster[6]>=7&&
         xbox_issued_raster[7]>1365&&xbox_issued_raster[8]==2&&xbox_issued_raster[9]==2&&
         xbox_issued_raster[10]>=29&&xbox_issued_raster[11]==14);
    xbox_issued_raster[15]=0x50415353;for(;;)Sleep(1000);
}
