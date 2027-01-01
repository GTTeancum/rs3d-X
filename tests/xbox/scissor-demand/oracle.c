// No device required. Deliberately use NULL scissor pointers on invalid
// groups: accounting must never mistake an equal stale rectangle for proof.
#include "xbox/scissor_demand.h"
#include <stdio.h>
#include <string.h>
#define REQUIRE(x) do{if(!(x)){printf("FAIL line %u\n",__LINE__);return 1;}}while(0)
int main(void){
 const uint16_t a[4]={3,5,257,261},b[4]={3,5,257,262};
 XboxScissorTracker s={0};xbox_ScissorSet(&s,false,NULL,NULL);
 xbox_ScissorReset(&s,XBOX_SCISSOR_BEGIN);xbox_ScissorSet(&s,false,a,a);
 xbox_ScissorSet(&s,true,a,b);xbox_ScissorSet(&s,true,a,a);xbox_ScissorHit(&s);
 xbox_ScissorReset(&s,XBOX_SCISSOR_BLIT);
 XboxScissorDemand c=xbox_ScissorTake(&s);
 REQUIRE(c.draws==5&&c.unknown==1&&c.begins==1&&c.blits==1&&c.from_begin==1&&
         c.from_blit==0&&c.changed==1&&c.same==1&&c.hits==1&&s.reason==XBOX_SCISSOR_BLIT);
 xbox_ScissorSet(&s,false,NULL,NULL);xbox_ScissorReset(&s,XBOX_SCISSOR_BLIT);
 xbox_ScissorReset(&s,XBOX_SCISSOR_BEGIN);xbox_ScissorSet(&s,false,NULL,NULL);
 for(unsigned i=0;i<64;++i){uint16_t v[4];memcpy(v,a,8);v[i/16]^=(uint16_t)(1u<<(i%16));
    xbox_ScissorSet(&s,true,v,a);}
 c=xbox_ScissorTake(&s);
 REQUIRE(c.draws==66&&c.unknown==0&&c.begins==1&&c.blits==1&&c.from_begin==1&&c.from_blit==1&&
         c.changed==64&&!c.same&&!c.hits&&!s.reason);
 memset(&s.count,0xff,sizeof s.count);xbox_ScissorHit(&s);xbox_ScissorReset(&s,XBOX_SCISSOR_BEGIN);
 xbox_ScissorSet(&s,false,NULL,NULL);xbox_ScissorSet(&s,true,a,b);xbox_ScissorSet(&s,true,a,a);
 c=xbox_ScissorTake(&s);
 XboxScissorDemand max;memset(&max,0xff,sizeof max);REQUIRE(!memcmp(&c,&max,sizeof max));
 puts("PASS: each draw exactly once; stale/null never reused, all 64 bits, cross-window invalidation, saturation");return 0;
}
