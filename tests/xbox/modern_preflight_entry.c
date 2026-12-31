// Reports the same real state/ordered-submission checks on host and target.
#include <stdint.h>
#if defined(RS3D_PREFLIGHT_GUEST)
#include <windows.h>
#include <hal/debug.h>
#else
#include <stdio.h>
#endif
volatile uint32_t xbox_preflight_receipt[20];extern volatile uint32_t rs3d_submit_receipt[16];
extern int rs3d_preflight_validate(void),rs3d_submit_host(void);
int main(void){
 xbox_preflight_receipt[0]=0x5046434bu;int status=rs3d_preflight_validate();if(!status)status=rs3d_submit_host();
 const unsigned from[]={1,2,3,4,5,10,11,14};for(unsigned i=0;i<8;i++)xbox_preflight_receipt[6+i]=rs3d_submit_receipt[from[i]];
 xbox_preflight_receipt[14]=status;xbox_preflight_receipt[15]=status?0x4641494cu:0x50415353u;
#if defined(RS3D_PREFLIGHT_GUEST)
 debugPrint("Native state preflight %s: %u records, %u ordered cases\n",status?"FAIL":"PASS",xbox_preflight_receipt[1],xbox_preflight_receipt[8]);for(;;)Sleep(1000);
#else
 for(unsigned i=0;i<20;i++)printf("%u%c",xbox_preflight_receipt[i],i==19?'\n':' ');
#endif
 return status;
}
