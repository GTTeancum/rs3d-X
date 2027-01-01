// Host comparison only: build the actual private-scope native display-list
// producer twice and write canonical TL/row, ordered keys and clipped results.
// No title/media original inputs; manufactured geometry in every case.
#include <stdio.h>
#include "bgfx_glue/modern_exec.c"
#include "xbox/modern_clip.h"
#include "xbox/modern_state.h"
#if defined(RS3D_TEST_WIDE_FAN_GUARDS)
#include "gather_tl_fan_guards.h"
#endif
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions={.filter=MODERN_FILTER_ORIGINAL};
static unsigned frames,queued,keys,triangles,rejected,clipped,empty,synthetic=123;
static uint32_t next_u(void){synthetic=synthetic*1664525u+1013904223u;return synthetic;}
static float value(unsigned n){return ((int)(next_u()%(2*n+1))-(int)n)/64.0f;}
static void put(const void *p,size_t n){if(fwrite(p,1,n,stdout)!=n)abort();}
static void word(unsigned n){put(&n,sizeof n);}
// Only unavailable PC raytrace/reflect hooks; must NOT execute in this scope.
int modern_TexColor(u16 tex,f32 u,f32 v,f32 rgb[3]){(void)tex;(void)u;(void)v;(void)rgb;abort();}
#if defined(RS3D_TEST_TL_CARRY_RUNS)
static unsigned carryAccepted[4][2],carryRejected,carryJoined,carryStarted;
static void carry_poly_test(const u16 *idx,u32 n,u8 tex,u8 smooth)
{
    unsigned v=s_outCount,k=s_drawCount;
    GpuPoly(idx,n,tex,smooth);
    if(s_outCount==v){if(s_drawCount!=k)abort();++carryRejected;return;}
    if(s_outCount-v!=(n-2)*3 || (s_drawCount!=k && s_drawCount!=k+1))abort();
    ++carryAccepted[(tex!=0)*2+(smooth!=0)][n-3];
    if(s_drawCount==k)++carryJoined;else ++carryStarted;
}
#endif
static void run(unsigned iteration)
{
    s_outCount=s_drawCount=0;
    const u16 idx[]={0,1,2,3}; D3DTLVERTEX v[8]; LitCorner original_lit[8];
    float view[8][3]; ModernDraw key={0};
    for(unsigned i=0;i<8;i++){
        v[i]=(D3DTLVERTEX){value(30000),value(22000),.5f,1.0f+(float)(i&3)*.125f,
                            next_u(),next_u(),value(512),value(512)};
        for(unsigned j=0;j<3;j++){
            view[i][j]=value(8000);original_lit[i].pos[j]=value(8000);original_lit[i].normal[j]=value(64);
        }
    }
    unsigned corner=3+(iteration%6);
    key.state=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_ALWAYS;
    key.texture=UINT16_MAX;key.scissor[2]=640;key.scissor[3]=480;
    bool lit=(iteration&3u)!=0;
    Fan(&key,v,corner,lit?original_lit:NULL,(int)(iteration%31)-3,
        iteration&1?(const float (*)[3])view:NULL);
    // Two identical neighboring keys must still coalesce; change then restore.
    Fan(&key,v,3,lit?original_lit:NULL,(int)(iteration%31)-3,NULL);
    key.state|=BGFX_STATE_WRITE_Z;Fan(&key,v,4,NULL,-1,NULL);
    DrawFan(v,4);
    Fill(7,6,111,94,0x5a884422u,iteration&1,(iteration>>1)&1,(iteration>>2)&1);
    s_rtView=(iteration%11)==0;s_noCast=1;s_terrain=s_rtView;s_viewGroup=0;
    s_needView=(iteration&1);s_shine=0;s_frameAo=0;s_frameFog=0;
    s_polyRow=iteration%7==0?4:-1;
    for(unsigned i=0;i<4;i++){
        Vert *q=&s_verts[i];q->tl=v[i];q->x=value(iteration%2?64:320);q->y=value(160);
        q->z=(float)(next_u()%65)/64.0f;q->w=1.0f+(float)(i&3)*.25f;
        q->code=(iteration%17==0)?OUT_RIGHT:0;q->u=value(65);q->v=value(65);
        memcpy(q->view,view[i],sizeof q->view);memcpy(q->normal,original_lit[i].normal,sizeof q->normal);
    }
    g.textured=iteration&1;g.texture=17;g.cull=CULL_NONE;g.blend=BLEND_OFF;
    g.fogOn=iteration%5==0;g.fogStartZ=.2f;g.fogScale=3;g.fogColor=0xffabcdef;
    g.colorSource=0;g.alphaSource=0;g.alphaTest=0;g.zTest=1;g.zWrite=1;
    g.flatColor=next_u();g.uv.uBias=.25f;g.uv.vBias=.75f;g.uv.uScale=.5f;g.uv.vScale=2;
    g.depthScale=iteration%2==0?.7f:0;g.depthNear=.2f;
    g.halfW=320;g.halfH=240;g.screenX=320;g.screenY=240;
    GpuPoly(idx,3+(iteration&1),g.textured,(iteration>>1)&1);
#if defined(RS3D_TEST_TL_CARRY_RUNS)
    // Neighboring actual GpuPoly runs, through MakeKey, Reserve/Fan, state
    // validation and six-plane clipping, with both arities and every pair
    // of texture and shading choices. First repeat shares its key, then
    // changing cull splits it; restoring cull is a separate ordered run.
    for(unsigned k=0;k<4;++k){
        const uint8_t tex=(k&1)?255:0, smooth=(k&2)?2:0;
        g.textured=tex;g.cull=CULL_NONE;
        carry_poly_test(idx,3,tex,smooth);g.flatColor^=0x5a11e9d3u;
        carry_poly_test(idx,4,tex,smooth);
        g.cull=CULL_CW;carry_poly_test(idx,3+(iteration&1),tex,smooth);
        g.cull=CULL_NONE;carry_poly_test(idx,4-(iteration&1),tex,smooth);
    }
#endif
    word(s_outCount);word(s_drawCount);queued+=s_outCount;keys+=s_drawCount;
    for(unsigned i=0;i<s_outCount;i++){put(&s_out[i].tl,sizeof s_out[i].tl);put(&s_out[i].row,sizeof s_out[i].row);}
    for(unsigned j=0;j<s_drawCount;j++){
        const ModernDraw *d=&s_draws[j];put(d,sizeof *d);XboxNvState state;
        word(xbox_ModernState(d,&state)); // preserve all state rejection gates
        for(unsigned k=0;k<d->count;k+=3){
            D3DTLVERTEX dst[XBOX_MODERN_CLIPPED_MAX];uint32_t n=0xabcde;
            bool ok=xbox_ModernClipTriangle(d,s_out+d->first+k,dst,&n);
            word(ok);word(n);++triangles;
            if(!ok){++rejected;continue;}
            if(n>XBOX_MODERN_CLIPPED_MAX)abort();
            if(!n)++empty;clipped+=n;put(dst,n*sizeof *dst);
        }
    }
    ++frames;
}
int main(void)
{
#if defined(RS3D_TEST_WIDE_FAN_GUARDS)
    if(!gather_fan_guard_tests())return 1;
#endif
    g_menuScaleD3D.width=640;g_menuScaleD3D.modeHeight=480;
    g.viewport[2]=640;g.viewport[3]=480;
    s_verts=calloc(MAX_VERTS,sizeof *s_verts);if(!s_verts)return 1;
#if defined(RS3D_TEST_TL_CARRY_RUNS)
    for(unsigned i=0;i<512;i++)run(i); // 17 real GpuPoly calls per iteration
    unsigned actual=0;
    for(unsigned k=0;k<4;k++)for(unsigned arity=0;arity<2;arity++){
        if(!carryAccepted[k][arity])abort();word(carryAccepted[k][arity]);
        actual+=carryAccepted[k][arity];
    }
    if(actual+carryRejected!=512u*16u || actual!=carryJoined+carryStarted ||
       !carryRejected || !carryJoined || !carryStarted)abort();
    fprintf(stderr,"GpuPoly tagged calls=%u queued=%u culled=%u coalesced=%u started=%u all 8 flag/arity buckets reached\n",
        actual+carryRejected,actual,carryRejected,carryJoined,carryStarted);

#else
    for(unsigned i=0;i<4096;i++)run(i);
#endif
    fprintf(stderr,"stride=%zu initial=%zu frames=%u verts=%u keys=%u triangles=%u declined=%u clipped-output=%u empty=%u\n",
        sizeof(ModernVert),sizeof(ModernVert)*s_outMax,frames,queued,keys,triangles,rejected,clipped,empty);
    return !(s_outMax==65536&&clipped&&empty&&rejected&&queued);
}
