#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "api.h"
#ifdef QUEUE_HOST
#include <stdio.h>
#else
#include <windows.h>
#endif
volatile uint32_t xbox_growable_queue_receipt[32];
/* These arrays hold independently captured original CPU-submit outputs, not game data. */
enum { VM=101000, PM=6100 };
typedef struct CaptureRun {u32 n;u32 s[20];} CaptureRun;
static D3DTLVERTEX oldTL[VM];
static CaptureRun oldRuns[PM];
static unsigned lane,mPackets,mRows,newPackets,newRows,issues,first,full,packetComp,rowsComp;
static unsigned gatherRows,gatherRuns,layouts;
static void check(int ok,unsigned id){if(!ok){if(!issues)first=id;++issues;}}
static void canon(u32 v[20],const XboxNvState *s)
{
    memset(v,0,20*sizeof *v);
    v[0]=s->color;v[1]=s->alpha;v[2]=s->depth;v[3]=s->blend;v[4]=s->cull;
    v[5]=s->rgba_write_mask;v[6]=s->depth_write;v[7]=s->linear_filter;v[8]=s->clamp_u;
    v[9]=s->clamp_v;v[10]=s->alpha_test;v[11]=s->fog;v[12]=s->fog_argb;
    for(u32 j=0;j<4;j++)v[13+j]=s->scissor[j];
#if defined(RS3D_NV2A_ORIGINAL_DITHER)
    v[17]=s->original_dither;
#endif
}
bool xbox_NvDrawTL(const D3DTLVERTEX *v,u32 n,const XboxNvState *st,const XboxNvTexture *tex)
{
    if(!v||!st||tex||!n||n>4095||n%3) {check(0,1);return false;}
    u32 s[20];canon(s,st);
    if(!lane) {
        if(mPackets>=PM||mRows+n>VM){check(0,2);return false;}
        oldRuns[mPackets].n=n;memcpy(oldRuns[mPackets++].s,s,sizeof s);
        memcpy(oldTL+mRows,v,n*sizeof *v);mRows+=n;
    } else {
        if(newPackets>=mPackets||newRows+n>mRows||oldRuns[newPackets].n!=n){check(0,3);return false;}
        check(!memcmp(oldRuns[newPackets].s,s,sizeof s),4);
        check(!memcmp(oldTL+newRows,v,n*sizeof*v),5);
        full+=n==4095;++newPackets;newRows+=n;++packetComp;rowsComp+=n;
    }
    return true;
}
static void list(unsigned fans)
{
    /* Long single run crosses 4095; alternations then cross both keys' original 2048 seed. */
    for(unsigned i=0;i<fans;i++) {
        const unsigned group=i<6000?0:(i-6000)/3+1, n=i%37==0?12:i%2?3:4;
        ModernDraw d;memset(&d,0,sizeof d);
        d.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_ALWAYS;
        d.texture=UINT16_MAX;
        d.scissor[0]=group%19;d.scissor[1]=group%17;
        d.scissor[2]=640-d.scissor[0];d.scissor[3]=480-d.scissor[1];
        d.fogColor=group*2654435761u;d.first=0xa0010000u+i;d.count=0xbfea8d20u-i;
        D3DTLVERTEX v[12];
        for(unsigned k=0;k<n;k++){
            D3DTLVERTEX *t=v+k;t->sx=(float)((17*i+k*7)%627)+.25f;t->sy=(float)((13*i+k*5)%461)+.5f;
            t->sz=(float)((i+k)%129)/128.f;t->rhw=.125f*(1+(k&3));
            t->color=0xff000000u|(0x76bb65u*(i+1+k)&0xffffffu);t->specular=0x772b0040u+i+k;
            t->tu=(float)(i%1323+k)/16.f;t->tv=(float)(k+i%128)/32.f;
        }
        queue_reference.emit(&d,v,n);queue_candidate.emit(&d,v,n);
        if(i==0){QueueSnap a=queue_reference.snap(),b=queue_candidate.snap();
            if(a.vc==65536&&b.vc==EXPECTED_SEED&&a.rc==2048&&b.rc==512)++layouts;
        }
    }
}
static void compare(QueueSnap a,QueueSnap b)
{
    if(a.n!=b.n||a.r!=b.r||a.n>VM||a.r>PM){check(0,6);return;}
    check(!a.wrong&&!b.wrong&&a.n&&a.r,7);
    check(!memcmp(a.v,b.v,(size_t)a.n*sizeof*a.v),8);
    check(!memcmp(a.d,b.d,(size_t)a.r*sizeof*a.d),9);
    gatherRows+=a.n;gatherRuns+=a.r;
    mPackets=mRows=newPackets=newRows=0;XboxModernSubmitStats x={0},y={0};
    lane=0;check(xbox_ModernSubmitDraws(a.v,a.n,a.d,a.r,NULL,NULL,&x),10);
    lane=1;check(xbox_ModernSubmitDraws(b.v,b.n,b.d,b.r,NULL,NULL,&y),11);
    check(!memcmp(&x,&y,sizeof x)&&x.inputTriangles==a.n/3&&x.outputTriangles==x.inputTriangles&&!x.clippedAway&&!x.textureBinds,12);
    check(mRows==newRows&&mRows==a.n&&newPackets==mPackets&&x.packets==mPackets,13);
}
int main(void)
{
    volatile u32 *z=xbox_growable_queue_receipt;
    _Static_assert(sizeof(ModernVert)==36&&sizeof(ModernDraw)==96,"native ABI");
    for(unsigned mode=0;mode<2;mode++) {
        queue_reference.reset(mode);queue_candidate.reset(mode);list(18000);
        QueueSnap a=queue_reference.snap(),b=queue_candidate.snap();
        z[8]=a.n;z[9]=a.r;z[10]=a.vc;z[11]=b.vc;z[12]=a.rc;z[13]=b.rc;
        check(a.n>65536&&a.r>2048&&a.vc==131072&&b.vc==131072&&a.rc==8192/2&&b.rc==4096,14);
        check(a.vg==1&&a.rg==1&&b.vg==(EXPECTED_SEED==16384?3u:4u)&&b.rg==3,15);
        compare(a,b);
        if(mode==1) {
            check(a.vf==a.vg+1&&a.rf==a.rg+1&&b.vf==b.vg+1&&b.rf==b.rg+1,16);
            check(a.retries==a.vf+a.rf&&b.retries==b.vf+b.rf,17);
            z[14]=a.retries;z[15]=b.retries;z[16]=a.vg;z[17]=b.vg;z[18]=a.rg;z[19]=b.rg;
        } else check(!a.vf&&!a.rf&&!b.vf&&!b.rf&&!a.retries&&!b.retries,18);
        queue_reference.next();queue_candidate.next();list(411);
        QueueSnap c=queue_reference.snap(),d=queue_candidate.snap();
        check(c.v==a.v&&c.d==a.d&&d.v==b.v&&d.d==b.d&&c.vc==a.vc&&d.vc==b.vc&&c.retries==a.retries&&d.retries==b.retries,19);
        compare(c,d);
    }
    check(layouts==2&&full>0&&packetComp>8000&&rowsComp==gatherRows,20);
    queue_reference.reset(0);queue_candidate.reset(0);
    z[1]=issues;z[2]=first;z[3]=layouts;z[4]=gatherRows;z[5]=gatherRuns;z[6]=packetComp;z[7]=rowsComp;
    z[20]=full;z[21]=EXPECTED_SEED;z[22]=512;z[23]=2;z[24]=4;
    z[31]=issues?0x4641494cu:0x50415353u;__asm__ volatile("":::"memory");z[0]=0x51534544u;
#ifdef QUEUE_HOST
    for(unsigned i=0;i<32;i++)printf("%u%c",z[i],i==31?'\n':' ');return issues!=0;
#else
    for(;;)Sleep(1000);return 0;
#endif
}
