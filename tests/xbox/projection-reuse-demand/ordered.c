// Actual original clip/state/run sources, deterministic synthetic geometry.
// Compares ordered GPU callback stream, all TL bytes, status, resolver order
// and faults. The GPU boundary is replaced, the clipper is not.
#include "xbox/projection_reuse_demand.h"
#include "xbox/modern_submit.h"
#include "xbox/projection_reuse_demand.inc"
#include <stdio.h>
#define RS3D_HOST_ORACLE 1
#define RS3D_PREFLIGHT_FIXTURE 1
#define rs3d_submit_direct projection_oracle_entry
#include "modern_submit_parity_fixture.c"
#undef rs3d_submit_direct
static unsigned obs_good,obs_bad,obs_route[4],obs_packets;
bool projection_measured(const ModernVert*,uint32_t,const ModernDraw*,uint32_t,XboxModernTextureResolver,void*,XboxModernSubmitStats*);
bool projection_oracle_entry(const ModernVert*v,uint32_t n,const ModernDraw*d,uint32_t dc,XboxModernTextureResolver r,void*c,XboxModernSubmitStats*z){
    pr_serial=0;
    bool ok=projection_measured(v,n,d,dc,r,c,z);
    XboxProjectionDemand a=xbox_pr_take();
    VERIFY(a.submits==1&&a.sampled==1&&a.complete==(unsigned)ok&&a.dropped==!ok&&!a.saturated&&!a.nested);
    if(ok){
        obs_good++;obs_packets+=z->packets;
        uint32_t t=0;for(unsigned i=0;i<4;i++){t+=a.route[i];obs_route[i]+=a.route[i];}
        VERIFY(t==z->inputTriangles&&a.resets==z->packets&&a.runs==dc&&!a.conflicting&&!a.fallback_all3&&!a.pos_conflicting&&!a.pos_fallback_all3&&!a.payload_differ);
        VERIFY(a.corners==3*(t-a.route[XPR_SCREEN])&&a.raw_hits<=a.corners&&a.compatible<=a.raw_hits&&a.exact<=a.compatible);
    }else{obs_bad++;VERIFY(!a.corners&&!a.route[0]&&!a.route[1]&&!a.route[2]&&!a.route[3]);}
    return ok;
}
int main(void){
    int err=rs3d_submit_host();if(err||failed||!obs_good||!obs_bad||!obs_packets||!obs_route[0]||!obs_route[1]||!obs_route[2]||!obs_route[3]){
        fprintf(stderr,"FAIL ordered projection demand at line %u, %u cases/%u rows\n",where,casecount,parity);return 1;}
    printf("PASS real ordered submit/clip, %u cases %u accepted %u discarded %u packets %u exact TL rows, route %u/%u/%u/%u\n",
        casecount,obs_good,obs_bad,obs_packets,parity,obs_route[0],obs_route[1],obs_route[2],obs_route[3]);return 0;
}
