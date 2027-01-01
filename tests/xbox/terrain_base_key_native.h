// Included only by the donor-free full display-list fixture. One guest runs
// both the original per-triangle construction and the patch-local cache,
// drawing identical synthetic DLOP_HEIGHTMAP lists into real NV2A pictures.
#if !defined(RS3D_NV2A_GATHER_TERRAIN_KEY) || !defined(MODERN_NATIVE_TL_QUEUE)
#error native terrain-key witness needs the actual compact terrain-key renderer
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND) || defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
#include "xbox/render_detail.h"
#endif
volatile uint32_t xbox_terrain_dl_receipt[16];
uint32_t xbox_test_use_terrain_base;
static unsigned terrain_key_count,terrain_cull_mask;
void xbox_TestTerrainBaseNote(unsigned c){++terrain_key_count;terrain_cull_mask|=1u<<c;}
static void terrain_require(bool yes,unsigned issue) {
    if(!yes){xbox_terrain_dl_receipt[14]=issue;xbox_terrain_dl_receipt[15]=UINT32_C(0x4641494c);fail("terrain-key display-list witness");}
}
static void terrain_add(HalDLBlock *b,unsigned *offset,const void *cmd,unsigned size) {
    terrain_require(*offset+size<=sizeof b->data,1);memcpy(b->data+*offset,cmd,size);*offset+=size;
}
static uint32_t terrain_control_picture[640u*480u];
#if defined(RS3D_NV2A_TERRAIN_TRI_SPECIALIZE)
uint32_t xbox_test_terrain_tri_enable, xbox_test_terrain_tri_calls;
volatile uint32_t xbox_terrain_tri_receipt[12];
static void terrain_check_specialized(HalDLBlock *block,uint32_t expected_sum)
{
    volatile uint32_t *p=xbox_terrain_tri_receipt;
    p[0]=UINT32_C(0x54524933);p[1]=xbox_test_terrain_tri_calls;
    terrain_require(!p[1],18); // first two passes ran the generic producer
    xbox_test_terrain_tri_enable=1;xbox_test_use_terrain_base=1;
    terrain_key_count=terrain_cull_mask=0;
    terrain_require(modern_RenderFrame(block->data),19);modern_Flip();
    p[2]=xbox_test_terrain_tri_calls;p[3]=terrain_key_count;p[4]=terrain_cull_mask;
    terrain_require(p[2]==72 && p[3]==3 && p[4]==6,20);
    u32 pitch=0;const u32 *pic=xbox_NvReadPresented(&pitch);
    terrain_require(pic && pitch>=640u*4u,21);
    uint32_t mismatch=0,sum=2166136261u;
    for(unsigned y=0;y<480;y++){
        const uint32_t *line=(const uint32_t*)((const uint8_t*)pic+y*pitch);
        for(unsigned x=0;x<640;x++){
            const uint32_t v=line[x];sum=(sum^v)*16777619u;
            mismatch+=v!=terrain_control_picture[y*640+x];
        }
    }
    p[5]=640u*480u;p[6]=mismatch;p[7]=expected_sum;p[8]=sum;p[9]=3;
    terrain_require(!mismatch && expected_sum==sum,22);
    xbox_test_terrain_tri_enable=0;p[11]=UINT32_C(0x50415353);
}
#endif
static void verify_terrain_key_native(void) {
    volatile uint32_t *r=xbox_terrain_dl_receipt;r[0]=UINT32_C(0x544b444c);
    terrain_require(modern_SetMode(640,480,32,0,0,1),2);
    g_halWidth=640;g_halHeight=480;g_halBorderTop=0;g_halModeHeight=480;
    static HalDLBlock block;unsigned offset=0;
    static HalMatrix mv;mv.m[0]=mv.m[4]=mv.m[8]=1;
    // Orthographic: grid x/z become clip x/y; depth=.5 and w=1.
    static HalMatrix44 pr;pr.m[0]=pr.m[6]=pr.m[15]=1;pr.m[11]=.5f;
    static s8 h[25];static u8 rgba[25*4];
    for(unsigned i=0;i<25;i++){rgba[i*4]=0x60;rgba[i*4+1]=0xc0;rgba[i*4+2]=0x30;rgba[i*4+3]=255;}
    HalDLHeader begin={.op=DLOP_BEGIN_VIEW};terrain_add(&block,&offset,&begin,sizeof begin);
    HalDLPointer proj={.op=DLOP_PROJECTION,.projection=&pr};terrain_add(&block,&offset,&proj,sizeof proj);
    HalDLViewport vp={.op=DLOP_VIEWPORT,.x1=639,.y1=479,.zNear=1,.zFar=64};terrain_add(&block,&offset,&vp,sizeof vp);
    HalDLScreen screen={.op=DLOP_SCREEN,.centerX=320,.centerY=240,.width=640,.height=480};terrain_add(&block,&offset,&screen,sizeof screen);
    HalDLPointer load={.op=DLOP_LOAD_MATRIX,.matrix=&mv};terrain_add(&block,&offset,&load,sizeof load);
    HalDLRenderMode mode={.op=DLOP_RENDER_MODE};terrain_add(&block,&offset,&mode,sizeof mode);
    HalDLHeader depth={.op=DLOP_DEPTH};terrain_add(&block,&offset,&depth,sizeof depth);
    HalDLHeader mat={.op=DLOP_MATERIAL};terrain_add(&block,&offset,&mat,sizeof mat);
    HalDLHeader cc={.op=DLOP_CULL};terrain_add(&block,&offset,&cc,sizeof cc);
    HalDLClear clear={DLOP_CLEAR,1,1,0,0x11,0x22,0x33,255};terrain_add(&block,&offset,&clear,sizeof clear);
    HalDLHeightmap hm={.op=DLOP_HEIGHTMAP,.textured=0};
    hm.patch.x=hm.patch.z=-128;hm.patch.unk_20=5;hm.patch.unk_22=64;hm.patch.heights=h;hm.patch.colors=rgba;
    terrain_add(&block,&offset,&hm,sizeof hm); // 32 ordinary, no seam
    cc.b1=1;terrain_add(&block,&offset,&cc,sizeof cc);
    memset(hm.patch.edgeLod,1,sizeof hm.patch.edgeLod);hm.patch.unk_2e=1;
    terrain_add(&block,&offset,&hm,sizeof hm); // 32 CW plus 8 no-cull seam triangles
    HalDLHeader end={.op=DLOP_END};terrain_add(&block,&offset,&end,sizeof end);
    for(unsigned pass=0;pass<2;pass++){
        terrain_key_count=terrain_cull_mask=0;xbox_test_use_terrain_base=pass;
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND) || defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
        (void)xbox_RdetailTake();
#endif
        terrain_require(modern_RenderFrame(block.data),3+pass);
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND) || defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
        const XboxRenderDetail detail=xbox_RdetailTake();
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
        const XboxTerrainSortDemand* sw=&detail.terrain_sort;
        terrain_require(sw->patches==2 && sw->nodes==72 && !sw->dropped && sw->forward==31 && sw->backward==39
            && !sw->interior && sw->hops==70 && sw->compares==70 && sw->peak==1 &&
            sw->hist[0]==2 && sw->hist[1]==70,17+pass);
        for(unsigned j=2;j<9;++j)terrain_require(!sw->hist[j],19+pass);
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND)
        terrain_require(detail.terrain_patches==2 && detail.terrain_nodes==72 &&
            detail.terrain_key_patches==(pass?2u:0u) && detail.terrain_key_nodes==(pass?72u:0u) &&
            detail.terrain_key_admitted==(pass?72u:0u) && detail.terrain_key_built==(pass?3u:0u) &&
            detail.terrain_zero==0 && detail.terrain_one==pass && detail.terrain_two==pass,13+pass);
#endif
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
        const XboxTerrainRunDemand* rrun=&detail.terrain_run;
        terrain_require(rrun->attempts==pass*72u && rrun->accepted==pass*72u && !rrun->failed &&
            rrun->started+rrun->extended==pass*72u && rrun->same==pass*69u &&
            rrun->equal==rrun->same && !rrun->different && !rrun->unexpected,15+pass);
#endif
        modern_Flip();
        r[1+pass]=terrain_key_count;r[3+pass]=terrain_cull_mask;
        terrain_require(terrain_key_count==(pass?3u:72u)&&terrain_cull_mask==6,5+pass);
        u32 pitch=0;const u32 *pic=xbox_NvReadPresented(&pitch);
        terrain_require(pic&&pitch>=640*4,7+pass);
        uint32_t fg=0,bg=0,mismatch=0,sum=2166136261u;
        for(unsigned y=0;y<480;y++){
            const uint32_t *line=(const uint32_t*)((const uint8_t*)pic+y*pitch);
            for(unsigned x=0;x<640;x++){
                const uint32_t v=line[x],i=y*640+x;sum=(sum^v)*16777619u;
                if(pass)mismatch+=v!=terrain_control_picture[i];else terrain_control_picture[i]=v;
                fg+=v==0xff60c030u;bg+=v==0xff112233u;
                if(x==320&&y==240)r[9]=v;if(x==4&&y==4)r[10]=v;
            }
        }
        r[5]=640*480;r[6]=mismatch;r[7]=bg;r[8]=fg;r[11+pass]=sum;
        terrain_require(r[9]==0xff60c030u&&r[10]==0xff112233u&&fg>30000&&bg>100000,9+pass);
        terrain_require(!mismatch,11);
    }
    terrain_require(r[11]==r[12],12);
#if defined(RS3D_NV2A_TERRAIN_TRI_SPECIALIZE)
    terrain_check_specialized(&block,r[12]);
#endif
    r[13]=2;r[15]=UINT32_C(0x50415353);
}
