// The baseline and sampled submissions traverse the actual clip/state sources.
// Only GPU calls and the clock are test doubles in this host differential.
#include "xbox/submit_phase_profile.h"
#include "xbox/modern_submit.h"
#include <stdio.h>
#define RS3D_HOST_ORACLE 1
#define RS3D_PREFLIGHT_FIXTURE 1
#define xbox_NvDrawTL phase_oracle_draw
#define rs3d_submit_direct phase_oracle_entry
#include "modern_submit_parity_fixture.c"
#undef xbox_NvDrawTL
#undef rs3d_submit_direct
static uint64_t test_now;static unsigned ok_cases,bad_cases,checked_pkts;
uint64_t xbox_RdetailNow(void){return ++test_now;}
#include "xbox/submit_phase_meter.inc"
bool phase_measured(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
bool xbox_NvDrawTL(const D3DTLVERTEX*v,uint32_t n,const XboxNvState*s,const XboxNvTexture*t){
    XSP_NATIVE(XSP_PACK);bool ok=phase_oracle_draw(v,n,s,t);XSP_NATIVE(XSP_DRIVER);return ok;
}
bool phase_oracle_entry(const ModernVert*v,uint32_t n,const ModernDraw*d,uint32_t dc,XboxModernTextureResolver r,void*c,XboxModernSubmitStats*z){
    sp_seq=0; // Each synthetic case explicitly challenges the selected path.
    xbox_sp_open(20);bool ok=phase_measured(v,n,d,dc,r,c,z);
    if(ok)xbox_sp_close(1,22,z->inputTriangles,z->outputTriangles,z->packets);else xbox_sp_close(0,0,0,0,0);
    XboxSubmitPhaseSample a=sp_take();VERIFY(a.eligible==1&&a.chosen==1&&a.good==(unsigned)ok&&a.drop==!ok&&!a.invalid);
    if(ok){++ok_cases;checked_pkts+=a.packets;VERIFY(a.packets==z->packets&&a.verts==3*z->outputTriangles&&a.in==z->inputTriangles&&a.kernel_ms==2&&a.total);uint64_t sum=0;for(unsigned i=0;i<XSP_COUNT;++i)sum+=a.q[i];VERIFY(sum==a.total);}else{++bad_cases;VERIFY(!a.total&&!a.packets&&!a.verts);}return ok;
}
int main(void){int err=rs3d_submit_host();if(err||failed||!ok_cases||!bad_cases||!checked_pkts){fprintf(stderr,"FAIL ordered observation case line=%u\n",where);return 1;}
 printf("PASS original ordered clip/run outputs, callbacks and faults: %u cases, %u accepted samples, %u discarded failures, %u accepted packets; %u exact TL vertices across controls\n",casecount,ok_cases,bad_cases,checked_pkts,parity);return 0;}
