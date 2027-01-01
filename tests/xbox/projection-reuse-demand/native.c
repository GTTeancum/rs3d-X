// A real Xbox clip + ordered submit fixture. Only the GPU packet sink is a
// checking double: this is a CPU demand witness, not a scanout or FPS test.
#include "xbox/projection_reuse_demand.h"
#include "xbox/projection_reuse_demand.inc"
#include "xbox/modern_submit.h"
#include <bgfx/c99/bgfx.h>
#ifdef RS3D_PR_HOST_RECEIPT
#include <stdio.h>
#else
#include <windows.h>
#endif
volatile uint32_t xbox_projection_demand_receipt[24];
static ModernVert rows[33];static ModernDraw runs[3];
static D3DTLVERTEX saved[96];static uint32_t spans[6],total,pk,index_,ofs,lane,bad;
bool xbox_pr_reference(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
bool xbox_NvDrawTL(const D3DTLVERTEX* v,uint32_t n,const XboxNvState* s,const XboxNvTexture* t){
    if(!s||t||!n||n%3||n+ofs>96||index_>=6){bad=1;return false;}
    if(!lane){spans[index_]=n;memcpy(saved+ofs,v,n*sizeof *v);}
    else if(n!=spans[index_]||memcmp(saved+ofs,v,n*sizeof *v)){bad=2;return false;}
    index_++;ofs+=n;return true;
}
static int fixture(void){
    ModernVert abc[3]={0};
    for(unsigned i=0;i<3;i++){
        abc[i].tl=(D3DTLVERTEX){.sx=(float)((int)i-1)*0.5f,.sy=i==1?0.5f:-0.5f,
            .sz=0.25f,.rhw=1.0f,.tu=(float)i*0.25f,.tv=0.5f,
            .color=0xff010204u+i*971u,.specular=0x01020304u};abc[i].row=-1;
    }
    for(unsigned j=0;j<33;j++)rows[j]=abc[j%3];
    for(unsigned i=0;i<3;i++){rows[6+i].tl.color^=0x10001u;rows[6+i].tl.tv=0.75f;}
    rows[9].tl.sx=-2.0f;for(unsigned i=12;i<15;i++)rows[i].tl.sx=-3.0f;
    rows[15].tl.sx=-2.0f;rows[16].tl.sx=-3.0f;
    for(unsigned k=0;k<3;k++){
        ModernDraw*d=&runs[k];d->state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;
        d->colorSource=d->alphaSource=XBOX_NV_VERTEX;d->scissor[2]=640;d->scissor[3]=480;
        d->pixel[0]=d->pixel[1]=320;d->pixel[2]=d->pixel[3]=240;
        d->clipSpace=k!=1;d->first=k==0?0:k==1?21:27;d->count=k==0?21:6;
    }
    XboxModernSubmitStats a={0},b={0};
    if(!xbox_pr_reference(rows,33,runs,3,NULL,NULL,&a)||bad){bad=3;return 0;}
    pk=index_;total=ofs;index_=ofs=0;lane=1;pr_serial=0;
    if(!xbox_ModernSubmitDraws(rows,33,runs,3,NULL,NULL,&b)||bad||index_!=pk||ofs!=total||memcmp(&a,&b,sizeof a)){bad=4;return 0;}
    XboxProjectionDemand q=xbox_pr_take();uint32_t sum=0;for(unsigned i=0;i<4;i++)sum+=q.route[i];
    if(q.submits!=1||q.sampled!=1||q.complete!=1||q.dropped||q.saturated||q.runs!=3||
      q.resets!=pk||q.route[XPR_SCREEN]!=2||q.route[XPR_INSIDE]!=6||q.route[XPR_EMPTY]!=1||q.route[XPR_CUT]!=2||
      sum!=b.inputTriangles||q.conflicting||q.pos_conflicting||q.fallback_all3||q.pos_fallback_all3||
      q.payload_differ||q.inside_hist[3]<1||q.pos_hist[3]<2||q.pos_exact<=q.exact){bad=5;return 0;}
    rows[0].row=0;pr_serial=0;
    if(xbox_ModernSubmitDraws(rows,33,runs,3,NULL,NULL,&b)){bad=6;return 0;}
    XboxProjectionDemand f=xbox_pr_take();
    if(!f.dropped||f.complete||f.corners||f.raw_hits||f.pos_hits){bad=7;return 0;}
    volatile uint32_t*r=xbox_projection_demand_receipt;
    r[2]=q.corners;r[3]=q.exact;r[4]=q.pos_exact;r[5]=q.inside_hist[3];r[6]=q.pos_hist[3];
    r[7]=q.route[0];r[8]=q.route[1];r[9]=q.route[2];r[10]=q.route[3];r[11]=q.runs;r[12]=pk;r[13]=total;
    r[14]=q.raw_hits;r[15]=q.compatible;r[16]=q.pos_hits;r[17]=q.pos_compatible;r[18]=f.dropped;
    r[19]=sizeof pr_tab+sizeof pr_pos;r[20]=q.conflicting;r[21]=q.pos_conflicting;r[22]=q.payload_differ;
    return 1;
}
int main(void){
    int ok=fixture();xbox_projection_demand_receipt[1]=bad;xbox_projection_demand_receipt[23]=ok?0x50415353u:0x4641494cu;
    __asm__ volatile("" ::: "memory");xbox_projection_demand_receipt[0]=0x50524a31u;
#ifdef RS3D_PR_HOST_RECEIPT
    for(unsigned i=0;i<24;i++)printf("%s%u",i?",":"",xbox_projection_demand_receipt[i]);puts("");
    return !ok;
#else
    for(;;)Sleep(1000);return 0;
#endif
}
