// Same actual Xbox GPU, framebuffer and device state, two compile-time
// scissor CPU implementations; rerun each prefix so every intermediate
// generation can be compared, without inserting fences between its draws.
#include "xbox/modern_state.h"
#include <bgfx/c99/bgfx.h>
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
bool fixtureStateRef(const ModernDraw*,XboxNvState*),fixtureStateOpt(const ModernDraw*,XboxNvState*);
bool fixtureRasterRef(const XboxNvState*,const XboxNvState*),fixtureRasterOpt(const XboxNvState*,const XboxNvState*);
enum{P=640*480};
volatile uint32_t xbox_scissor_raster[16],xbox_scissor_failure[8];
static uint32_t gold[P],pass,step,issued;
static const uint16_t rects[][4]={
 {13,17,23,21},{13,17,23,21},{269,17,23,21},{269,273,23,21},
 {269,273,279,21},{269,17,279,277},{269,17,279,277},{269,17,278,277},
 {269,17,278,276},{269,18,278,276},{270,18,278,276},{2,391,610,80}
};
static const uint32_t colors[]={0xffff0000u,0xff00ff00u,0xff0000ffu,0xffffff00u,0xffff00ffu,0xff00ffffu};
static void fail(uint32_t line){xbox_scissor_raster[14]=line;xbox_scissor_raster[15]=0x4641494c;for(;;)Sleep(1000);}
#define REQUIRE(x) do{if(!(x))fail(__LINE__);}while(0)
bool scissorFixturePredicate(const XboxNvState *a,const XboxNvState *b)
{
    ++xbox_scissor_raster[8+pass];
    return pass?fixtureRasterOpt(a,b):fixtureRasterRef(a,b);
}
void scissorFixtureIssue(const XboxNvState *s){
    REQUIRE(step<sizeof rects/sizeof *rects&&memcmp(s->scissor,rects[step],8)==0);
    ++issued;++xbox_scissor_raster[10+pass];
}
static void quad(D3DTLVERTEX v[6],uint32_t color){
    const float x[]={0,640,0,640,640,0},y[]={0,0,480,0,480,480};
    for(unsigned i=0;i<6;++i)v[i]=(D3DTLVERTEX){x[i],y[i],0.5f,1,color,0,0,0};
}
static void compare(unsigned n,bool current){
    uint32_t pitch=0;const uint32_t *p=current?xbox_NvReadBack(&pitch):xbox_NvReadPresented(&pitch);
    REQUIRE(p&&pitch==640*4);
    unsigned k=n-1,x=rects[k][0]+rects[k][2]/2,y=rects[k][1]+rects[k][3]/2;
    REQUIRE(p[y*640+x]==colors[k%6]&&p[639+479*640]==0xff122542u);
    for(unsigned i=0;i<P;++i){
        if(!pass&&current)gold[i]=p[i];
        else if(p[i]!=gold[i]){xbox_scissor_failure[0]=n;xbox_scissor_failure[1]=pass;
          xbox_scissor_failure[2]=current;xbox_scissor_failure[3]=i;xbox_scissor_failure[4]=gold[i];
          xbox_scissor_failure[5]=p[i];REQUIRE(false);}
    }
    xbox_scissor_raster[current?3:4]+=P;
}
int main(void){
    xbox_scissor_raster[0]=0x53435250;REQUIRE(xbox_NvInit());
    const unsigned count=sizeof rects/sizeof *rects;
    for(unsigned n=1;n<=count;++n){
       for(pass=0;pass<2;++pass){
         REQUIRE(xbox_NvBegin(0xff122542u));issued=0;unsigned expected=0;
         ModernDraw d={0};d.texture=UINT16_MAX;d.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;
         D3DTLVERTEX v[6];
         for(step=0;step<n;++step){
            memcpy(d.scissor,rects[step],8);XboxNvState s={0};
            REQUIRE(pass?fixtureStateOpt(&d,&s):fixtureStateRef(&d,&s));
            expected+=step==0||memcmp(rects[step],rects[step-1],8)!=0;
            quad(v,colors[step%6]);REQUIRE(xbox_NvDrawTL(v,6,&s,NULL));
            REQUIRE(issued==expected);++xbox_scissor_raster[5+pass];
         }
         // Invalid subsequent state must not issue a method or replace the previous scissor.
         d.scissor[2]=0;XboxNvState s={0};REQUIRE(!(pass?fixtureStateOpt(&d,&s):fixtureStateRef(&d,&s)));
         REQUIRE(!xbox_NvDrawTL(v,6,&s,NULL)&&issued==expected);++xbox_scissor_raster[7];
         compare(n,true);REQUIRE(xbox_NvPresent());compare(n,false);++xbox_scissor_raster[2];
       }
       ++xbox_scissor_raster[1];
    }
    REQUIRE(xbox_scissor_raster[8]==xbox_scissor_raster[9]&&xbox_scissor_raster[10]==xbox_scissor_raster[11]);
    REQUIRE(xbox_NvShutdown());xbox_scissor_raster[15]=0x50415353;
    for(;;)Sleep(1000);
}
