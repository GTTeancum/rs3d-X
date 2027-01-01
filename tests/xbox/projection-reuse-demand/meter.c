// Models only the observer's bookkeeping; actual clipping is covered separately.
#include "xbox/projection_reuse_demand.h"
#include "xbox/projection_reuse_demand.inc"
#include <stdio.h>
static XprEnv mock={.mx=0x1f80,.cw=0x037f};
void xbox_test_pr_env(uint32_t*m,uint16_t*c,uint16_t*s){*m=mock.mx;*c=mock.cw;*s=mock.sw;}
static ModernDraw d={.clipSpace=1};
static ModernVert v[3];
static D3DTLVERTEX out[3];
static unsigned checks;
#define TEST(x) do{checks++;if(!(x)){fprintf(stderr,"meter FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static void feed(unsigned tag,unsigned n){xbox_pr_arm(&d,v);xbox_pr_route(&d,v,tag);xbox_pr_seen(&d,v,out,n);}
static void start(void){pr_serial=0;xbox_pr_open();xbox_pr_run(&d);}
static XboxProjectionDemand close_ok(void){xbox_pr_close(1);return xbox_pr_take();}
int main(void){
    for(unsigned i=0;i<3;i++){
        v[i].tl.color=0xa1020304u+i*9367u;
        while((i>0&&pr_slot(&v[i])==pr_slot(&v[0]))||(i>1&&pr_slot(&v[i])==pr_slot(&v[1])))v[i].tl.color++;
        out[i].color=0xb9070605u+i*1356u;
    }
    for(unsigned i=0;i<3;i++){
        v[i].tl.sx=(float)i;v[i].tl.rhw=1;out[i]=v[i].tl;out[i].sy=10;
        while((i>0&&(pr_hash(&v[i],4)==pr_hash(&v[0],4)||pr_slot(&v[i])==pr_slot(&v[0])))||
              (i>1&&(pr_hash(&v[i],4)==pr_hash(&v[1],4)||pr_slot(&v[i])==pr_slot(&v[1]))))v[i].tl.sx+=1.0f;
    }
    start();feed(XPR_INSIDE,3);feed(XPR_INSIDE,3);
    XboxProjectionDemand a=close_ok();TEST(a.complete==1&&a.route[XPR_INSIDE]==2&&a.inside_hist[0]==1&&a.inside_hist[3]==1&&a.raw_hits==3&&a.exact==3&&!a.conflicting);
    TEST(a.pos_hits==3&&a.pos_exact==3&&a.pos_hist[3]==1&&!a.payload_differ);
    start();feed(XPR_INSIDE,3);for(unsigned i=0;i<3;i++){v[i].tl.color^=1;out[i].color^=1;v[i].tl.tu=out[i].tu=0.5f;}
    feed(XPR_INSIDE,3);a=close_ok();TEST(a.exact==0&&a.pos_exact==3&&a.pos_hist[3]==1&&!a.payload_differ);
    for(unsigned i=0;i<3;i++){v[i].tl.color^=1;out[i].color^=1;v[i].tl.tu=out[i].tu=0;}
    start();feed(XPR_INSIDE,3);out[0].tu=0.25f;feed(XPR_INSIDE,3);a=close_ok();TEST(a.payload_differ==1&&a.pos_exact==3&&a.conflicting==1);out[0].tu=0;
    start();feed(XPR_INSIDE,3);out[1].specular^=1;feed(XPR_INSIDE,3);out[1].specular^=1;
    a=close_ok();TEST(a.inside_hist[2]==1&&a.raw_hits==3&&a.compatible==3&&a.exact==2&&a.conflicting==1);
    start();feed(XPR_INSIDE,3);feed(XPR_CUT,3);feed(XPR_EMPTY,0);
    a=close_ok();TEST(a.route[XPR_CUT]==1&&a.route[XPR_EMPTY]==1&&a.world_hist[3]==2&&a.inside_hist[3]==0&&a.fallback_all3==2);
    start();feed(XPR_CUT,3);feed(XPR_INSIDE,3);xbox_pr_reset();feed(XPR_INSIDE,3);d.pixel[2]=-0.0f;feed(XPR_INSIDE,3);
    a=close_ok();TEST(a.exact==0&&a.inside_hist[0]==3&&a.resets==1&&a.state_changes==1);d.pixel[2]=0;
    start();feed(XPR_INSIDE,3);mock.mx^=0x8000u;feed(XPR_INSIDE,3);mock.mx^=0x8000u;
    a=close_ok();TEST(a.raw_hits==3&&a.compatible==0&&a.conflicting==0);
    start();mock.sw|=4;feed(XPR_INSIDE,3);mock.sw&=~4;feed(XPR_INSIDE,3);
    a=close_ok();TEST(a.raw_hits==3&&a.compatible==0&&!a.exact);
    start();feed(XPR_INSIDE,3);xbox_pr_arm(&d,v);mock.mx|=32;xbox_pr_route(&d,v,XPR_INSIDE);xbox_pr_seen(&d,v,out,3);
    a=close_ok();TEST(a.raw_hits==3&&!a.compatible);mock.mx&=~32;
    start();feed(XPR_INSIDE,3);const ModernVert old=v[0];do v[0].tl.color++;while(pr_slot(&v[0])!=pr_slot(&old));
    feed(XPR_INSIDE,3);a=close_ok();TEST(a.inside_hist[2]==1&&a.collisions>=1);v[0]=old;
    // Identical corners in a single triangle are never counted as past hits.
    const ModernVert old1=v[1],old2=v[2];const D3DTLVERTEX o1=out[1],o2=out[2];
    v[1]=v[2]=v[0];out[1]=out[2]=out[0];start();feed(XPR_INSIDE,3);a=close_ok();TEST(a.raw_hits==0&&a.inside_hist[0]==1);
    v[1]=old1;v[2]=old2;out[1]=o1;out[2]=o2;
    start();feed(XPR_INSIDE,3);xbox_pr_open();xbox_pr_close(1);a=close_ok();TEST(a.nested==1&&a.dropped==1&&!a.complete&&!a.corners);
    start();xbox_pr_arm(&d,(const ModernVert*)(uintptr_t)1);xbox_pr_close(0);a=xbox_pr_take();TEST(a.dropped==1&&!a.complete&&!a.corners);
    start();xbox_pr_arm(&d,v);xbox_pr_route(&d,v,XPR_INSIDE);xbox_pr_route(&d,v,XPR_CUT);xbox_pr_seen(&d,v,out,3);
    a=close_ok();TEST(a.dropped==1&&!a.complete);
    start();feed(XPR_INSIDE,3);xbox_pr_run(&d);feed(XPR_INSIDE,3);
    a=close_ok();TEST(a.runs==2&&!a.exact&&a.inside_hist[0]==2);
    d.clipSpace=0;start();feed(XPR_SCREEN,3);a=close_ok();TEST(a.route[XPR_SCREEN]==1&&!a.corners);
    pr_serial=0;for(unsigned i=0;i<1024;i++){xbox_pr_open();xbox_pr_close(1);}
    a=xbox_pr_take();TEST(a.submits==1024&&a.sampled==32&&a.complete==32&&!a.dropped);
    // x87 mask and changed-control states are ineligible even with identical rows.
    d.clipSpace=1;mock.cw&=~1u;start();feed(XPR_INSIDE,3);feed(XPR_INSIDE,3);a=close_ok();TEST(a.raw_hits==3&&!a.compatible);
    printf("PASS %u directed meter assertions; bounded table %zu bytes, state %zu bytes\n",checks,sizeof pr_tab,sizeof pr_prefix);return 0;
}
