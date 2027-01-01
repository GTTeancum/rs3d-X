#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "xbox/hd720_view.h"
int main(void){
 assert(XBOX_RASTER_W==1280&&XBOX_RASTER_H==720);
 assert(xbox_HdRasterX(0,false)==160&&xbox_HdRasterX(640,false)==1120);
 assert(xbox_HdRasterX(0,true)==0&&xbox_HdRasterX(640,true)==1280);
 assert(xbox_HdRasterX(320,true)==640&&xbox_HdRasterX(320,false)==640);
 assert(xbox_HdRasterY(0)==0&&xbox_HdRasterY(480)==720);
 // A 16:9 world lens has three quarters of its original horizontal scale, and identical vertical scale.
 for(int i=-100;i<=100;++i){float dx=i*0.75f,dy=i;
 assert(xbox_HdRasterX(320+dx,true)-640==xbox_HdRasterY(240+dy)-360);
 }
 for(int i=0;i<640;++i)for(int mode=0;mode<2;++mode){assert(xbox_HdEdgeX(i+1,mode)>xbox_HdEdgeX(i,mode));assert(xbox_HdEdgeX(i,mode)==(int)xbox_HdRasterX(i,mode));}
 for(int i=0;i<480;++i){assert(xbox_HdEdgeY(i+1)>xbox_HdEdgeY(i));assert(xbox_HdEdgeY(i)==(int)xbox_HdRasterY(i));}
 puts("PASS native720 logical mapping, safe area, full world extent, equal centered lens scale and adjacent edges");return 0;
}
