// Check the real private producer with a recording boundary. The separate
// raster fixture links nv2a_draw.c itself, including its actual consumer.
#define RS3D_HOST_ORACLE 1
#define RS3D_PREFLIGHT_FIXTURE 1
#define xbox_NvDrawTL issued_record_draw
#include "modern_submit_parity_fixture.c"
#undef xbox_NvDrawTL
#include "xbox/issued_clip_internal.h"
#ifndef XBOX_ISSUED_CLIP
#error This fixture requires the actual active private receiver configuration
#endif
#if defined(RS3D_ISSUED_HOST)
#include <stdio.h>
#else
#include <windows.h>
#endif
extern bool rs_issued_clip_reference(const D3DTLVERTEX*,uint32_t);
extern bool rs_issued_clip_checked(const D3DTLVERTEX*,uint32_t);
extern unsigned rs_issued_numeric(void);
extern volatile uint32_t xbox_issued_numeric[12];
volatile uint32_t xbox_issued_ordered[20];
static unsigned abandon,abandoned,issued_calls,unarmed,duplicates,mutations[2],mixed[2],next_hook,subcase;
static void poison(float *v){uint32_t bits=0x7f800001u;memcpy(v,&bits,4);}
static void outside(void){
    uint32_t n=17;VERIFY(xbox_ModernTakeIssuedClip(&n)==NULL&&!n);
    VERIFY(!xbox_NvDrawIssuedClip(NULL,NULL));++unarmed;
}
static void current_change(void){
    outside();++mutations[phase];
    if(subcase&1)poison(&vert[N-1].tl.sx);
    else draw[0].clipSpace=0;
}
static bool common(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    // The overflow submits the preceding batch AFTER the next triangle was
    // already clipped. Observe the left-over projected vertices followed by
    // genuinely screen-space source in its successor, rather than guessing
    // packet class from the current draw descriptor.
    if(next_hook==2&&subcase==0&&nd==1){
        unsigned world=0,screen=0;
        for(unsigned i=0;i<n;++i){world+=v[i].sx>4.0f;screen+=v[i].sx<=4.0f;}
        if(world&&screen)++mixed[phase];
    }
    bool ack=issued_record_draw(v,n,s,t);
    if(next_hook==2&&nd==1)current_change();
    return ack;
}
bool xbox_NvDrawTL(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    return rs_issued_clip_reference(v,n)&&common(v,n,s,t);
}
bool xbox_NvDrawIssuedClip(const XboxNvState*s,const XboxNvTexture*t){
    uint32_t n=19;
    if(abandon){abandon=0;VERIFY(!xbox_ModernTakeIssuedClip(NULL));
        VERIFY(!xbox_ModernTakeIssuedClip(&n)&&!n);++abandoned;return false;}
    const D3DTLVERTEX*v=xbox_ModernTakeIssuedClip(&n);
    if(!v){VERIFY(!n);return false;}
    ++issued_calls;uint32_t other=23;VERIFY(!xbox_ModernTakeIssuedClip(&other)&&!other);++duplicates;
    return rs_issued_clip_checked(v,n)&&common(v,n,s,t);
}
static const XboxNvTexture *res(uint16_t k,void*ctx){
    const XboxNvTexture*t=resolve(k,ctx);outside();
    if(next_hook==1&&ng==1)current_change();
    return t;
}
static void extra(unsigned hook,unsigned sub){
    setup(1,N,2);draw[0].colorSource=XBOX_NV_TEXTURE;next_hook=hook;subcase=sub;
    ModernDraw src=draw[0];ModernVert end=vert[N-1];XboxModernSubmitStats a,b,sentinel;
    memset(&a,0x57,sizeof a);b=sentinel=a;phase=0;point=used=ng=nd=0;
    unsigned old=mutations[0],old2=mutations[1];
    bool ok=rs3d_submit_ref(vert,N,draw,1,res,pool,&a);unsigned ngold=ng,ndold=nd;
    draw[0]=src;vert[N-1]=end;phase=1;ng=nd=readat=readv=0;
    bool same=rs3d_submit_direct(vert,N,draw,1,res,pool,&b);
    VERIFY(ok==(sub==0)&&ok==same&&ngold==ng&&ndold==nd&&readat==used&&readv==point&&!memcmp(&a,&b,sizeof a));
    VERIFY(mutations[0]==old+1&&mutations[1]==old2+1);if(!ok)VERIFY(!memcmp(&a,&sentinel,sizeof a));
    if(hook==2)VERIFY(ndold&&trace[1].n>=4074);
    next_hook=0;draw[0]=src;vert[N-1]=end;outside();
}
int main(void){
    xbox_issued_ordered[0]=0x43534241;unsigned e=rs_issued_numeric();if(e){failed=1;where=e;}
    if(!failed)(void)suite();
    for(unsigned h=1;h<=2;++h)for(unsigned s=0;s<2;++s)extra(h,s);
    setup(1,3,0);phase=1;XboxModernSubmitStats lost,sentinel;memset(&lost,0x6a,sizeof lost);sentinel=lost;
    abandon=1;VERIFY(!rs3d_submit_direct(vert,3,draw,1,res,pool,&lost)&&!memcmp(&lost,&sentinel,sizeof lost));
    outside();VERIFY(abandoned==1&&!abandon);
    VERIFY(mixed[0]&&mixed[1]&&issued_calls>100&&issued_calls==duplicates&&unarmed>=10);
    xbox_issued_ordered[1]=casecount;xbox_issued_ordered[2]=parity;xbox_issued_ordered[3]=totalpackets;
    xbox_issued_ordered[4]=issued_calls;xbox_issued_ordered[5]=duplicates;xbox_issued_ordered[6]=unarmed;
    xbox_issued_ordered[7]=mutations[0];xbox_issued_ordered[8]=mutations[1];
    xbox_issued_ordered[9]=mixed[0];xbox_issued_ordered[10]=mixed[1];xbox_issued_ordered[11]=largest;
    xbox_issued_ordered[12]=xbox_issued_numeric[1];xbox_issued_ordered[13]=xbox_issued_numeric[6];
    xbox_issued_ordered[16]=abandoned;
    xbox_issued_ordered[14]=where;xbox_issued_ordered[15]=failed?0x4641494c:0x50415353;
#if defined(RS3D_ISSUED_HOST)
    for(unsigned i=0;i<16;++i)printf("%u%c",xbox_issued_ordered[i],i==15?'\n':' ');
    for(unsigned i=0;i<12;++i)printf("%u%c",xbox_issued_numeric[i],i==11?'\n':' ');
#else
    for(;;)Sleep(1000);
#endif
    return failed?1:0;
}
