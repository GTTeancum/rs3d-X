#include <stdio.h>
#define RS3D_HOST_ORACLE 1
#define RS3D_PREFLIGHT_FIXTURE 1
#include "modern_submit_parity_fixture.c"
unsigned hist[2][8];
void xip_ordered_note(unsigned mask,unsigned inside){if(mask>7||inside>1)failed=1;else ++hist[inside][mask];}
int main(void){int r=rs3d_submit_host();unsigned partial=0;for(unsigned i=1;i<7;i++)partial+=hist[1][i];if(r||failed||!hist[1][7]||!hist[0][0]){fprintf(stderr,"FAIL ordered comparison line %u masks partial%u complete%u fallback%u\n",where,partial,hist[1][7],hist[0][0]);return 1;}printf("PASS complete ordered GPU stream: %u cases %u packets %u TL rows; real inside partial %u full %u, unseeded fallback %u\n",casecount,totalpackets,parity,partial,hist[1][7],hist[0][0]);return 0;}
