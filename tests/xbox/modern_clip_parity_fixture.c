// Exact native i386 regression for the wholly-inside fast path against the
// same source's unoptimized six-plane clipping path.
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "xbox/modern_clip.h"
extern bool xbox_ModernClipReference(const ModernDraw*,const ModernVert[3],
    D3DTLVERTEX[XBOX_MODERN_CLIPPED_MAX],uint32_t*);
volatile uint32_t xbox_clip_receipt[10];
static uint32_t rng;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static float unit(void){return (float)(next()&65535)/65535.0f;}
static void inputs(unsigned i,ModernDraw *d,ModernVert v[3])
{
    memset(d,0,sizeof *d);memset(v,0,3*sizeof *v);
    d->clipSpace=(i%11)!=0;
    d->pixel[0]=320;d->pixel[1]=320.5f;d->pixel[2]=240;d->pixel[3]=240.5f;
    d->depth[0]=(i%7)?1.001f:0.0f;d->depth[1]=0.25f;
    d->fog=i&1;d->fogZ[0]=0.3f;d->fogZ[1]=400.0f;
    for(unsigned j=0;j<3;++j){
        float w=0.26f+unit()*300.0f;
        float extent=i%5==0?3.0f:0.95f;
        v[j].row=-1;
        v[j].tl=(D3DTLVERTEX){
            d->clipSpace?(unit()*2-1)*w*extent:unit()*640.0f,
            d->clipSpace?(unit()*2-1)*w*extent:unit()*480.0f,
            unit(),d->clipSpace?w:1.0f/(w+1.0f),
            next(),0xff000000,unit(),unit()};
    }
    if(i%127==0)v[0].row=0;
    if(i%271==0)v[1].tl.rhw=0;
    if(i%13==0){
        const uint32_t edges[]={0x7f800000,0xff800000,0x7fc00000,0x7fa00001,
            0,0x80000000,1,0x80000001,0x7f7fffff,0xff7fffff};
        float f;
        uint32_t bits=edges[(i/13)%10];memcpy(&f,&bits,4);
        switch((i/130)%9){
        case 0:v[0].tl.sx=f;break;
        case 1:v[1].tl.sy=f;break;
        case 2:v[2].tl.sz=f;break;
        case 3:v[1].tl.rhw=f;break;
        case 4:v[0].tl.tu=f;break;
        case 5:v[2].row=f;break;
        case 6:d->pixel[0]=f;break;
        case 7:d->depth[0]=f;break;
        default:d->fogZ[0]=f;break;
        }
    }
}
static void finish(bool pass,unsigned stage){xbox_clip_receipt[8]=stage;xbox_clip_receipt[9]=pass?0x50415353:0x4641494c;for(;;)Sleep(1000);}
int main(void)
{
    xbox_clip_receipt[0]=0x52534350;
    const unsigned N=50000;
    rng=0x30250f01u;
    for(unsigned i=0;i<N;++i){
        ModernDraw d;ModernVert v[3];inputs(i,&d,v);
        D3DTLVERTEX a[XBOX_MODERN_CLIPPED_MAX],b[XBOX_MODERN_CLIPPED_MAX];
        memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
        uint32_t na=0x12345678,nb=0x12345678;
        bool ra=xbox_ModernClipReference(&d,v,a,&na),rb=xbox_ModernClipTriangle(&d,v,b,&nb);
        if(ra!=rb || na!=nb || memcmp(a,b,sizeof a))finish(false,i+1);
        xbox_clip_receipt[1]++;
        if(!ra)xbox_clip_receipt[2]++;
        else if(!na)xbox_clip_receipt[3]++;
        else if(na==3)xbox_clip_receipt[4]++;
        else xbox_clip_receipt[5]++;
    }
    for(unsigned pass=0;pass<2;++pass){
        rng=0x30250f01u;
        DWORD start=GetTickCount();
        uint32_t acc=0;
        for(unsigned i=0;i<N;++i){
            ModernDraw d;ModernVert v[3];inputs(i,&d,v);
            D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX];uint32_t n=0;
            bool ok=pass?xbox_ModernClipTriangle(&d,v,out,&n):xbox_ModernClipReference(&d,v,out,&n);
            acc+=ok?n:0;
        }
        xbox_clip_receipt[6+pass]=GetTickCount()-start;
        if(acc==0)finish(false,N+1);
    }
    finish(true,N);
}
