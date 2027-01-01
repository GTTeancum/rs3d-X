// Independent known-geometry witnesses plus a separately compiled literal
// six-plane reference. No scene files or title assets. Capture no screenshot.
#include "xbox/modern_clip.h"
#include "xbox/modern_state.h"
#include <stdint.h>
#include <string.h>
#ifdef RS3D_HD_CLIP_HOST
#include <stdio.h>
#else
#include <windows.h>
#endif
bool xbox_hd_reference(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
bool xbox_sd_baseline(const ModernDraw*,const ModernVert[3],D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
bool xbox_sd_state(const ModernDraw*,XboxNvState*);
bool xbox_sd_preflight(const ModernDraw*,bool);
volatile uint32_t xbox_hd_clip_receipt[24];
enum { W=1280,H=720 };
typedef struct { uint32_t pre[4];D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];uint32_t post[4]; } Guard;
static unsigned failures,at,cases,unchanged,newly_visible,right,bottom,near_,far_,screen,bytes,refs;
static uint32_t rng=0x3dc1a0f5;
static uint32_t next(void){rng=rng*1664525u+1013904223u;return rng;}
#define HC(x) do{if(!(x)){if(!failures)at=__LINE__;failures++;}}while(0)
static ModernDraw draw(void){ModernDraw d={0};d.clipSpace=1;d.pixel[0]=d.pixel[2]=1;return d;}
static ModernVert row(float x,float y,float z,float w,unsigned i){
    ModernVert a={0};a.row=-1;a.tl=(D3DTLVERTEX){.sx=x,.sy=y,.sz=z,.rhw=w,
    .color=0x903c120bu + i*0x090a0b11u,.specular=0x2458a004u,.tu=(float)i*.25f,.tv=(float)i*.125f};return a;
}
static void start(Guard*g){memset(g,0xa7,sizeof *g);}
static void guards(Guard*g){for(unsigned i=0;i<4;i++){HC(g->pre[i]==0xa7a7a7a7u);HC(g->post[i]==0xa7a7a7a7u);}}
static void one(ModernDraw*d,ModernVert v[3],int expect,int sd,int edge){
    Guard a,b,c;uint32_t an=~0u,bn=~0u,cn=~0u;start(&a);start(&b);start(&c);++cases;
    bool x=xbox_ModernClipTriangle(d,v,a.out,&an),y=xbox_hd_reference(d,v,b.out,&bn),z=xbox_sd_baseline(d,v,c.out,&cn);
    guards(&a);guards(&b);guards(&c);HC(x==y&&an==bn);
    if(!x){HC(expect<0&&an==~0u&&a.out[0].color==0xa7a7a7a7u);return;}
    HC(an<=21&&an%3==0);if(an>21)return;
    HC(!memcmp(a.out,b.out,an*sizeof *a.out));bytes+=an*sizeof *a.out;refs++;
    if(expect>=0)HC(an==(uint32_t)expect);
    if(sd>=0){HC(z&&cn==(uint32_t)sd);if(z&&cn==an&&!memcmp(a.out,c.out,an*sizeof *a.out))unchanged++;
       if(z&&cn==0&&an)newly_visible++;}
    if(an<XBOX_MODERN_CLIPPED_MAX)HC(a.out[an].color==0xa7a7a7a7u);
    unsigned contacts=0;
    for(unsigned i=0;i<an;i++){
        D3DTLVERTEX q=a.out[i];if(!d->clipSpace){screen++;continue;}
        HC(q.sx>=0&&q.sx<=W&&q.sy>=0&&q.sy<=H&&q.sz>=0&&q.sz<=1&&q.rhw>0);
        if(edge==1&&q.sx==W){contacts++;right++;}
        if(edge==2&&q.sy==H){contacts++;bottom++;}
        if(edge==3&&q.sz==0){contacts++;near_++;}
        if(edge==4&&q.sz==1){contacts++;far_++;}
    }
    if(edge)HC(contacts>=2);
}
static uint32_t scissor_oracle(void){
    static const struct { uint16_t xywh[4]; int hd,sd; } vectors[]={
      {{0,0,1280,720},1,0},{{1279,719,1,1},1,0},{{640,480,640,240},1,0},{{639,479,1,1},1,1},
      {{0,0,640,480},1,1},{{0,0,1281,720},0,0},{{0,0,1280,721},0,0},{{1280,719,1,1},0,0},
      {{1279,720,1,1},0,0},{{65535,65535,65535,65535},0,0},{{640,480,0,10},0,0},{{10,10,10,0},0,0}};
    const unsigned count=sizeof vectors/sizeof *vectors;
    for(unsigned i=0;i<count;i++){
        ModernDraw d={0};memcpy(d.scissor,vectors[i].xywh,8);
        XboxNvState hd,sd;memset(&hd,0xa3,sizeof hd);memset(&sd,0xa3,sizeof sd);
        HC(xbox_ModernState(&d,&hd)==!!vectors[i].hd&&xbox_sd_state(&d,&sd)==!!vectors[i].sd);
        HC(xbox_ModernStatePreflight(&d,false)==!!vectors[i].hd&&xbox_sd_preflight(&d,false)==!!vectors[i].sd);
        if(vectors[i].hd)HC(!memcmp(hd.scissor,vectors[i].xywh,8));
        if(vectors[i].sd)HC(!memcmp(sd.scissor,hd.scissor,8));
    }
    return count;
}
static int run(void){
    ModernDraw d=draw();ModernVert v[3];
    v[0]=row(900,600,.25f,1,0);v[1]=row(1152,600,.5f,1,1);v[2]=row(960,704,.75f,1,2);
    one(&d,v,3,0,0);                                      // right/bottom detail absent from SD
    v[0]=row(1256,280,.5f,1,0);v[1]=row(1304,328,.5f,1,1);v[2]=row(1256,376,.5f,1,2);
    one(&d,v,6,0,1);                                      // true homogeneous right intersection
    v[0]=row(160,696,.5f,1,0);v[1]=row(192,744,.5f,1,1);v[2]=row(224,696,.5f,1,2);
    one(&d,v,6,0,2);                                      // true bottom intersection
    v[0]=row(32,64,-.5f,1,0);v[1]=row(64,96,.5f,1,1);v[2]=row(96,64,.5f,1,2);
    one(&d,v,6,6,3);v[0].tl.sz=1.5f;one(&d,v,6,6,4);     // existing near/far rules
    for(unsigned i=0;i<3;i++)v[i]=row(2560,1440,.5f,2,i);
    one(&d,v,3,0,0);                                      // exactly on right AND bottom, w=2
    for(unsigned i=0;i<3;i++)v[i]=row(2580,1400,.5f,2,i);
    one(&d,v,0,0,0);
    d.clipSpace=0;one(&d,v,3,3,0);d.clipSpace=1;           // screen passthrough deliberately unchanged
    v[0].row=0;one(&d,v,-1,-1,0);v[0].row=-1;
    uint32_t nan_bits=0x7fc00001u;memcpy(&v[0].tl.sx,&nan_bits,4);one(&d,v,-1,-1,0);
    // Rational world samples include -x,-y,z-near,z-far, and all six physical planes.
    // A separate six-plane baseline determines count/order and per-byte output for each.
    for(unsigned k=0;k<768;k++){
        for(unsigned i=0;i<3;i++){float w=(float)(1u<<(next()&3u));float x=(float)((int)(next()%1900)-300);
           float y=(float)((int)(next()%1120)-220);float z=(float)((int)(next()%129)-32)*.015625f;
           v[i]=row(x*w,y*w,z,w,i);}
        one(&d,v,-2,-1,0);
    }
    unsigned scissor_cases=scissor_oracle();
    HC(cases==778&&refs>=766&&newly_visible>=4&&right>=2&&bottom>=2&&near_>=2&&far_>=2&&screen==3&&unchanged>=2);
    volatile uint32_t *r=xbox_hd_clip_receipt;
    r[1]=failures;r[2]=at;r[3]=cases;r[4]=refs;r[5]=newly_visible;r[6]=right;r[7]=bottom;r[8]=near_;r[9]=far_;r[10]=unchanged;r[11]=screen;r[12]=bytes;
    r[13]=1280;r[14]=720;r[15]=640;r[16]=480;r[17]=scissor_cases;r[23]=failures?0x4641494cu:0x50415353u;
    __asm__ volatile("" ::: "memory");r[0]=0x48444331u;return !!failures;
}
int main(void){int e=run();
#ifdef RS3D_HD_CLIP_HOST
    for(unsigned i=0;i<24;i++)printf("%s%u",i?",":"",xbox_hd_clip_receipt[i]);puts("");return e;
#else
    (void)e;for(;;)Sleep(1000);return 0;
#endif
}
