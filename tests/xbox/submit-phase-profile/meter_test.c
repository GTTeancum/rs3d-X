// Independently authored deterministic state machine; no donor data or emulator.
#include <assert.h>
#include <stdio.h>
#include "xbox/submit_phase_profile.h"
static uint64_t when;static unsigned reads;
uint64_t xbox_RdetailNow(void){++reads;return when;}
#include "xbox/submit_phase_meter.inc"
static void chosen(void){sp_seq=0;when=10;xbox_sp_open(100);assert(xbox_sp_gate==1);}
static void bad(void){XboxSubmitPhaseSample s=sp_take();assert(s.eligible==1&&s.chosen==1&&s.good==0&&s.drop==1&&!s.total&&!s.packets&&!s.verts&&!xbox_sp_gate);}
int main(void){
 when=100;xbox_sp_open(1000);assert(xbox_sp_gate==1);
 when=110;XSP_OUTER(XSP_STATE);when=125;XSP_OUTER(XSP_CLIP);
 when=165;XSP_OPEN_PACKET(6);when=170;XSP_NATIVE(XSP_FENCE);when=181;XSP_NATIVE(XSP_CHECK);
 when=185;XSP_NATIVE(XSP_PACK);when=205;XSP_NATIVE(XSP_DRIVER);when=225;XSP_CLOSE_PACKET();
 when=250;xbox_sp_close(1,1003,3,2,1);
 XboxSubmitPhaseSample s=sp_take();const unsigned e[]={10,15,65,9,11,20,20};
 for(unsigned i=0;i<XSP_COUNT;++i)assert(s.q[i]==e[i]);
 assert(s.eligible==1&&s.chosen==1&&s.good==1&&!s.drop&&!s.invalid&&s.total==150&&s.stamps==10&&reads==10&&s.in==3&&s.out==2&&s.verts==6&&s.packets==1&&s.fences==1&&s.kernel_ms==3);
 // No clocks outside sampled submissions; rotation's second selected call is index 45.
 for(unsigned i=1;i<45;++i){xbox_sp_open(500);assert(!xbox_sp_gate);XSP_OUTER(XSP_STATE);XSP_OPEN_PACKET(3);XSP_NATIVE(XSP_PACK);XSP_CLOSE_PACKET();xbox_sp_close(1,501,1,1,1);}
 assert(reads==10);s=sp_take();assert(s.eligible==44&&!s.chosen&&!s.good&&!s.total);
 xbox_sp_open(1);assert(xbox_sp_gate==1);xbox_sp_open(2);assert(!xbox_sp_gate);xbox_sp_close(1,3,1,1,1);xbox_sp_close(1,4,1,1,1);bad();
 chosen();when=9;XSP_OUTER(XSP_STATE);xbox_sp_close(1,100,0,0,0);bad();
 chosen();XSP_OUTER(XSP_CLIP);XSP_OPEN_PACKET(3);XSP_NATIVE(XSP_PACK);XSP_CLOSE_PACKET();xbox_sp_close(1,100,1,1,1);bad(); // no FIFO end
 chosen();XSP_OUTER(XSP_CLIP);XSP_OPEN_PACKET(3);xbox_sp_close(0,0,0,0,0);bad(); // failure within original call
 chosen();XSP_OUTER(XSP_CLIP);XSP_OPEN_PACKET(3);XSP_NATIVE(XSP_PACK);XSP_NATIVE(XSP_DRIVER);XSP_CLOSE_PACKET();xbox_sp_close(1,100,1,2,1);bad(); // mismatched original output
 chosen();xbox_sp_close(1,100,0,0,1);bad(); // missing original packet
 chosen();(void)sp_take();xbox_sp_close(1,101,0,0,0);bad(); // never cross a report with partial work
 sp_seq=0;when=111;xbox_sp_open(UINT32_MAX-1u);when=117;xbox_sp_close(1,2,3,0,0);s=sp_take();assert(s.kernel_ms==4&&s.total==6&&s.in==3&&!s.out&&!s.packets&&!s.invalid);
 // Rolling 32-submit selection, each complete 1,024-call cycle has all 32 within-block slots.
 sp_seq=0;uint32_t mask=0;for(unsigned i=0;i<1024;++i){xbox_sp_open(i);if(xbox_sp_gate)mask|=1u<<(i%32);xbox_sp_close(1,i,0,0,0);}s=sp_take();assert(mask==UINT32_MAX&&s.eligible==1024&&s.chosen==32&&s.good==32&&!s.drop&&!s.invalid);
 sp_window.eligible=UINT32_MAX;chosen();xbox_sp_close(1,100,0,0,0);s=sp_take();assert(s.invalid&&s.eligible==UINT32_MAX);
 puts("PASS original-bounded phases, exact disjoint raw ticks, separate wrapping kernel clock, sampled workload identity, unsampled no clocks, full rotation and fail-closed nesting/timing/packet/window/overflow");
}
