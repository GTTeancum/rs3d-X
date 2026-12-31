// Independent diagnostic accounting only. No rendering or title data.
#include "xbox/render_detail.h"
#include <inttypes.h>
#include <stdio.h>
static uint32_t s=11;
static uint32_t next(void){s=s*1664525u+1013904223u;return s;}
int main(void){
    uint32_t sizes[120]={0},n=0,live=0;
    for(unsigned wnd=0;wnd<200;wnd++){
        uint32_t peak=live,create=0,remove=0,plain=0,key=0,pal=0,clean=0,mip=0,src=0,sw=0,li=0,band=0,vs=0;
        uint64_t gt=0,pt=0,wt=0,ct=0;
        for(unsigned i=0;i<80;i++){
            unsigned k=next()%4,m=next()%2,bytes=16u*(1+next()%800);
            xbox_RdetailMaterial(k,m,bytes);
            if(k){src+=bytes;mip+=m;if(k==1)plain++;else if(k==2)key++;else pal++;}else clean++;
            unsigned geom=next()%750;uint64_t t1=next(),t2=next();
            xbox_RdetailGeometry(t1,t2,geom,36,65536*36);vs+=geom;gt+=t1;pt+=t2;
            bool add=n<119&&(!n||next()%3!=0);
            if(add){sizes[n++]=bytes;live+=bytes;if(live>peak)peak=live;create++;xbox_RdetailResidency(1,bytes);}
            else{unsigned size=sizes[--n];live-=size;remove++;xbox_RdetailResidency(0,size);}
            unsigned mode=next()&1u;t1=next();t2=next();
            xbox_RdetailUpload(mode,bytes,t1,t2);band+=bytes;wt+=t1;ct+=t2;if(mode)sw++;else li++;
        }
        XboxRenderDetail x=xbox_RdetailTake();
        if(x.live_bytes!=live||x.live_n!=n||x.live_peak!=peak||x.created!=create||x.destroyed!=remove||
           x.clean!=clean||x.plain!=plain||x.keyed!=key||x.paletted!=pal||x.mips!=mip||x.material_bytes!=src||
           x.gather_count!=80||x.vertices!=vs||x.gather_ticks!=gt||x.prep_ticks!=pt||x.stride!=36||
           x.arena_bytes!=65536*36||x.arena_peak!=65536*36||x.linear!=li||x.swizzled!=sw||
           x.upload_bytes!=band||x.fence_ticks!=wt||x.write_ticks!=ct)return 1;
        x=xbox_RdetailTake();
        if(x.live_n!=n||x.live_bytes!=live||x.live_peak!=live||x.created||x.destroyed||x.gather_count||
           x.gather_ticks||x.prep_ticks||x.upload_bytes||x.material_bytes||x.fence_ticks||x.write_ticks)return 2;
    }
    while(n)xbox_RdetailResidency(0,sizes[--n]);
    XboxRenderDetail f=xbox_RdetailTake();if(f.live_n||f.live_bytes)return 3;
    puts("200 windows; 16000 uploads, material resolves, producer intervals and residency operations; all cleared/retained fields exact.");
    return 0;
}
