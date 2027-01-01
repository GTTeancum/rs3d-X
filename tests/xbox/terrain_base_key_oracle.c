// Donor-free producer oracle: the real height grid, sorter, common-plane
// drop, Fan, allocator, state decoder and native clipper. No renderer mock.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <fenv.h>
#include <string.h>
static void *oracle_realloc(void *,size_t);
static unsigned keyCalls,keyMask;
#define RS3D_TEST_TERRAIN_BASE_NOTE(c) ((void)(++keyCalls,keyMask|=1u<<(c)))
#define realloc oracle_realloc
#include "bgfx_glue/modern_exec.c"
#undef realloc
#undef lrint
#undef lrintf
#include "xbox/modern_clip.h"
#include "xbox/modern_state.h"

unsigned char re_image[0x400000] __asm__("re_image");
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};
WorldMap world_hmap;
extern void *g_hmapBufA;
long xbox_lrintf(float f){return lrintf(f);}
long xbox_lrint(double f){return lrint(f);}
static unsigned texCalls,worldCalls;
int modern_TexColor(u16 tex,f32 u,f32 v,f32 rgb[3]) {
    (void)tex;(void)u;(void)v;++texCalls;rgb[0]=.25f;rgb[1]=.5f;rgb[2]=1;return 1;
}
f32 World_GetHeight(f32 x,f32 z,void *cache,void *out) {
    (void)x;(void)z;(void)cache;(void)out;++worldCalls;return 0;
}
static void die(const char *why){fprintf(stderr,"FAIL %s\n",why);exit(1);}
static void data(const void *p,size_t n){if(n&&fwrite(p,1,n,stdout)!=n)die("stream");}
static void word(uint32_t v){data(&v,sizeof v);}
static unsigned outBudget,drawBudget,outFaults,drawFaults,reallocs,successfulOut,successfulDraw;
static void *oracle_realloc(void *p,size_t size) {
    unsigned kind=p==s_out?1:p==s_draws?2:0; ++reallocs;
    if(!kind)die("unexpected allocation");
    word(0x70000000u|kind);word((uint32_t)size);
    if(kind==1&&outBudget){--outBudget;++outFaults;word(0);return NULL;}
    if(kind==2&&drawBudget){--drawBudget;++drawFaults;word(0);return NULL;}
    void *q=realloc(p,size);if(!q)die("environment exhausted");
    if(kind==1)++successfulOut;else ++successfulDraw;word(1);return q;
}
static unsigned cases,patches,totalSort,sortMask,draws,verts,triangles,clipout,declined,empty,statesOK,statesNo;
static unsigned eligibleKeys,fallbackKeys,bothClasses,allOut,seams[16],culls[4],guardSamples[10];
static unsigned sameRuns,changedRuns;
static f32 hs[128],cs[128*4],vs[128*3];static s8 heights[81];static u8 colors[81*4];
static HalMatrix model;static HalMatrix44 projection;
static void scratch(unsigned seed) {
    g_hmapBufA=hs;g_hmapBufB=cs;g_hmapBufC=vs;
    for(unsigned i=0;i<81;++i) {
        heights[i]=(s8)((int)((i*7+seed)%9)-4);
        for(unsigned k=0;k<4;k++)colors[i*4+k]=(u8)(i*29+k*67+seed*13);
    }
    memset(hs,0,sizeof hs);memset(cs,0,sizeof cs);memset(vs,0,sizeof vs);
}
static void snapshot(void) {
    word(s_outCount);word(s_drawCount);word(s_outMax);word(s_drawMax);
    data(s_out,s_outCount*sizeof*s_out);data(s_draws,s_drawCount*sizeof*s_draws);
    verts+=s_outCount;draws+=s_drawCount;
    for(unsigned j=0;j<s_drawCount;j++){
        const ModernDraw *d=&s_draws[j];XboxNvState st;memset(&st,0xab,sizeof st);
        bool ok=xbox_ModernState(d,&st);word(ok);data(&st,sizeof st);if(ok)statesOK++;else statesNo++;
        for(unsigned i=0;i<d->count;i+=3){
            D3DTLVERTEX result[XBOX_MODERN_CLIPPED_MAX];uint32_t n=0xabbacafe;
            bool a=xbox_ModernClipTriangle(d,s_out+d->first+i,result,&n);++triangles;word(a);word(n);
            if(!a){++declined;continue;}
            if(n>XBOX_MODERN_CLIPPED_MAX)die("clip overflow");
            if(!n)++empty;clipout+=n;data(result,n*sizeof *result);
        }
    }
}
static void run(unsigned mask,unsigned cull,unsigned dir,unsigned mode,unsigned size,unsigned fault,unsigned lod) {
    ++cases;word(0xc0000000u|cases);word(mask);word(cull);word(dir);word(mode);word(size);word(fault);word(lod);
    static const int rounds[]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};if(fesetround(rounds[cases&3]))die("round mode");
    scratch(cases);HeightPatch p={0};p.heights=heights;p.colors=colors;p.x=-96;p.z=-96;
    p.unk_20=(u16)size;p.unk_22=48;p.unk_2e=(u16)dir;
    p.lod=(u8)lod;
    for(unsigned j=0;j<4;j++){p.edgeLod[j]=(u8)(lod+((mask>>j)&1));p.morph[j+1]=(u16)(((size-1)>>lod)>=4?(1211+467*j):0);}
    p.morph[0]=(u16)(cases&1?12000:0);
    memset(&g,0,sizeof g);g.cull=(u8)cull;g.blend=BLEND_OFF;g.zTest=1;g.zWrite=1;
    g.texture=(u16)(7+cases%53);g.textured=cases&1;g.texFlags=(u16)((cases%4)<<8);
    g.colorSource=g.textured?1:0;g.alphaSource=g.textured?2:0;g.alphaTest=0;g.linear=cases&1;
    g.fogOn=(cases>>1)&1;g.fogStartZ=.1f;g.fogEndZ=1;g.fogScale=63;g.fogStart=1;g.fogEnd=9;
    g.fogColor=0xff123456;g.flatColor=0xbedd0000|cases;g.depthScale=.8f;g.depthNear=.2f;g.zNear=.5f;g.zFar=50;
    g.uv=(ModernTexScale){.uScale=2,.vScale=.5f,.uBias=.125f,.vBias=-.25f};
    g.screenX=320;g.screenY=240;g.halfW=320;g.halfH=-240;
    g.viewport[0]=0;g.viewport[1]=0;g.viewport[2]=640;g.viewport[3]=480;
    g.fixedDepth=(mode==6);g.fixedZ=.25f;g.fixedRhw=1;
#ifdef RS3D_NV2A_ORIGINAL_DITHER
    s_original_dither=(u8)(cases&1);
#endif
    s_lightMode=mode==9?MODERN_LIGHT_VERTEX:MODERN_LIGHT_ORIGINAL;
    s_rtView=mode==8;s_frameAo=mode==5;s_frameFog=mode==4?MODERN_FOG_DISTANCE:MODERN_FOG_ORIGINAL;
    s_shine=mode==7;s_needView=mode>=3&&mode!=6&&mode!=9;s_polyRow=-1;
    s_skyOpen=1;s_viewGroup=-2;s_lastGroup=-2;s_heightMap=NULL;s_heightsFrame=0;s_viewHasCamera=0;
    s_lensArea=0;memset(s_lens,0,sizeof s_lens);s_terrainSum=0;s_terrainCount=0;memset(s_skySum,0,sizeof s_skySum);
    s_modelView=s_needView?&model:NULL;s_projection=&projection;
    memset(&s_clipMatrix,0,sizeof s_clipMatrix);
    s_clipMatrix.m[0]=1;s_clipMatrix.m[5]=.125f;s_clipMatrix.m[6]=.8f;
    s_clipMatrix.m[8]=.03125f;s_clipMatrix.m[9]=.03125f;s_clipMatrix.m[10]=.125f;s_clipMatrix.m[11]=.5f;s_clipMatrix.m[15]=1;
    if(cases%9==0)s_clipMatrix.m[8]=s_clipMatrix.m[9]=s_clipMatrix.m[10]=0; // exact equal-depth sort runs
    s_clipMatrix.m[3]=mode==1?4.0f:mode==2?.96f:0;
    memset(s_verts,0,MAX_VERTS*sizeof *s_verts);
    for(unsigned i=0;i<size*size;i++){s_verts[i].tl.specular=0x4125678u+i;s_verts[i].tl.color=0x11f00900u+i;}
    s_outCount=s_drawCount=0;s_outMax=48;s_drawMax=1;
    s_out=calloc(s_outMax,sizeof *s_out);s_draws=calloc(s_drawMax,sizeof *s_draws);
    if(!s_out||!s_draws)die("initial allocation");
    outBudget=(fault==1||fault==3)?1:fault==4?2:0;
    drawBudget=(fault==2||fault==3)?1:fault==4?2:0;
    for(unsigned pass=0;pass<3;++pass){
        unsigned prev=s_drawCount;keyCalls=keyMask=0;word(0xc8000000u|pass);
        if(pass==2){
            g.textured=!g.textured;g.texture+=83;g.texFlags^=0x300;g.alphaTest=(u8)(g.textured&&((cases>>2)&1));
            g.colorSource=g.textured?2:0;g.alphaSource=g.textured?1:0;g.linear=!g.linear;
            g.fogOn=!g.fogOn;g.fogColor^=0x00c9aa17;g.fogStartZ=.2f;g.fogScale=141;
            g.zWrite=!g.zWrite;g.zTest=!g.zTest;g.blend=(cases&1)?BLEND_ALPHA:BLEND_ADD;
            g.viewport[0]=7;g.viewport[1]=5;g.viewport[2]=612;g.viewport[3]=450;
            g.screenX=287.25f;g.screenY=226.5f;g.halfW=305.125f;g.halfH=-222.75f;
            g.depthScale=(cases&1)?0:1.1f;g.depthNear=.125f;
            if(cases%11==0){const uint32_t q=UINT32_C(0x7fc12345),negzero=UINT32_C(0x80000000);
                memcpy(&g.fogStartZ,&q,4);memcpy(&g.depthNear,&negzero,4);}
            g_modernOptions.filter=MODERN_FILTER_ANISOTROPIC;
#ifdef RS3D_NV2A_ORIGINAL_DITHER
            s_original_dither^=1;
#endif
        }
        feclearexcept(FE_ALL_EXCEPT);DrawHeightmap(&p,g.textured);word((uint32_t)fetestexcept(FE_ALL_EXCEPT));++patches;
        if(g_hmapGridN!=(((size-1)>>lod)+1))die("unexpected grid width");
        if(g.cull!=cull||s_noCast||s_terrain||s_polyRow!=-1)die("patch state leak");
        word(s_sortCount);word(s_sortTail);word(s_sortDir);
        for(int k=s_sortTail;k!=-1;k=s_sort[k].prev){
            const SortNode *q=s_sort+k;data(q->v,sizeof q->v);word(q->skirt);data(&q->depth,sizeof q->depth);
        }
        totalSort+=s_sortCount;sortMask|=1u<<dir;seams[mask]++;culls[cull]++;guardSamples[mode]++;
        if(mode<=2){
            eligibleKeys+=keyCalls;
            if(keyMask==((1u<<CULL_NONE)|(1u<<CULL_CW)))bothClasses++;
            if(mode==1){if(keyCalls)die("all-out built a key");++allOut;}
#ifdef XBOX_TERRAIN_KEY_PROTOTYPES
            if(keyCalls>(cull==CULL_CW?2u:1u))die("more than one actual class construction");
#endif
        }else fallbackKeys+=keyCalls;
        if(pass==1&&s_drawCount==prev&&s_outCount)sameRuns++;
        if(pass==2&&s_drawCount>prev)changedRuns++;
        data(s_verts,size*size*sizeof *s_verts);word(s_lensArea);data(s_lens,sizeof s_lens);data(&s_terrainSum,sizeof s_terrainSum);
        word(s_terrainCount);data(s_skySum,sizeof s_skySum);word(texCalls);word(worldCalls);
        snapshot();
    }
    free(s_out);free(s_draws);s_out=NULL;s_draws=NULL;s_outCount=s_drawCount=s_outMax=s_drawMax=0;
    g_modernOptions.filter=MODERN_FILTER_ORIGINAL;
}
int main(void) {
    g_menuScaleD3D.width=640;g_menuScaleD3D.modeHeight=480;
    s_verts=calloc(MAX_VERTS,sizeof *s_verts);if(!s_verts)die("vertices");
    model.m[0]=model.m[4]=model.m[8]=1;projection.m[0]=projection.m[5]=projection.m[14]=1;
    for(unsigned mask=0;mask<16;mask++)for(unsigned c=1;c<=3;c++)for(unsigned dir=0;dir<2;dir++)
        for(unsigned mode=0;mode<10;mode++){
            if(mode>2&&mask!=3)continue;
            unsigned size=(mask%4==0)?9:5;
            run(mask,c,dir,mode,size,(mask+c+dir+mode)%5,0);
        }
    for(unsigned mask=0;mask<16;mask++)for(unsigned dir=0;dir<2;dir++)
        run(mask,CULL_CW,dir,0,5,mask%5,1); // authored 3x3 reduced grid
    run(0,CULL_CW,0,0,5,0,2);run(0,CULL_CW,1,0,5,3,2); // 2x2 corner grid
    for(unsigned mask=0;mask<16;mask++)if(!seams[mask])die("missing seam mask");
    for(unsigned i=0;i<10;i++)if(!guardSamples[i])die("missing guard");
    fprintf(stderr,"cases=%u patches=%u nodes=%u eligibleKeys=%u fallbackKeys=%u bothCulls=%u allOut=%u sameRuns=%u changedRuns=%u\n",
       cases,patches,totalSort,eligibleKeys,fallbackKeys,bothClasses,allOut,sameRuns,changedRuns);
    fprintf(stderr,"verts=%u draws=%u triangles=%u clippedOutput=%u declined=%u empty=%u acceptedStates=%u refusedStates=%u outFault=%u drawFault=%u grows=%u/%u\n",
       verts,draws,triangles,clipout,declined,empty,statesOK,statesNo,outFaults,drawFaults,successfulOut,successfulDraw);
    if(sortMask!=3||!bothClasses||!allOut||!sameRuns||!changedRuns||!outFaults||!drawFaults||!successfulOut||
       !successfulDraw||!clipout||!declined||!statesOK||!statesNo||!eligibleKeys||!fallbackKeys)die("coverage");
    return 0;
}
