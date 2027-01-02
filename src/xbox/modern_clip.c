#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "xbox/modern_clip.h"
#include "xbox/clip_run.h"
#include "xbox/projection_reuse_demand.h"
#include <math.h>
#include "xbox/float_bits.h"
#include <string.h>
#if defined(RS3D_NV2A_INLINE_PROJECTED_COPY) && defined(__has_builtin)
# if __has_builtin(__builtin_memcpy_inline)
#  define XBOX_HAVE_INLINE_PROJECTED_COPY 1
# endif
#endif

#if defined(RS3D_NV2A_CLIP_COUNTS)
#include "xbox/clip_path_counts.h"
static XboxClipPathCounts path_count;
static uint32_t add_count(uint32_t value, uint32_t delta)
{
    return delta > UINT32_MAX - value ? UINT32_MAX : value + delta;
}
static void fallback_work(unsigned empty,unsigned planes,unsigned edges,unsigned cuts)
{
    path_count.fallback=add_count(path_count.fallback,1);
    path_count.empty=add_count(path_count.empty,empty);
    path_count.planes=add_count(path_count.planes,planes);
    path_count.edges=add_count(path_count.edges,edges);
    path_count.cuts=add_count(path_count.cuts,cuts);
}
XboxClipPathCounts xbox_ClipPathCountsTake(void)
{
    XboxClipPathCounts result=path_count;
    path_count=(XboxClipPathCounts){0};
    return result;
}
#endif

#include "xbox/raster_size.h"

// Translation of vs_game.sc's position and original fog equations to
// homogeneous pixel/depth coordinates. Clip before perspective division.
typedef struct ClipVertex {
    float px, py, depth, w, u, v, color[4], fog;
} ClipVertex;
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
#include "xbox/inside_position_reuse.inc"
#endif

static float plane(const ClipVertex *v, unsigned p)
{
    switch(p) {
    case 0: return v->depth;
    case 1: return v->w-v->depth;
    case 2: return v->px;
    case 3: return XBOX_RASTER_WF*v->w-v->px;
    case 4: return v->py;
    default:return XBOX_RASTER_HF*v->w-v->py;
    }
}

// Only positive *normal* binary32 can bypass the stock finite/sign predicate.
// Both signed zeros, all denormals, all negative normals and every NaN/infinity
// go through the original short-circuit operation. No FP plane arithmetic moves.
#if defined(RS3D_NV2A_CLIP_NORMAL_RANGE) && defined(RS3D_FAST_FINITE) && !defined(RS3D_CLIP_REFERENCE)
#define XBOX_CLIP_NORMAL_RANGE 1
static __attribute__((noinline)) bool xbox_clip_plane_bad_literal(float d)
{
    return !xbox_Finite32(d)||d<0.0f;
}
#endif
#if defined(XBOX_CLIP_NORMAL_RANGE) || defined(RS3D_TEST_CLIP_NORMAL_PROBE)
#ifdef RS3D_TEST_CLIP_NORMAL_NOTE
extern void RS3D_TEST_CLIP_NORMAL_NOTE(unsigned fast,uint32_t raw);
#define CLIP_NORMAL_NOTE(f,v) do { uint32_t u_;__builtin_memcpy(&u_,&(v),4);RS3D_TEST_CLIP_NORMAL_NOTE(f,u_); } while(0)
#else
#define CLIP_NORMAL_NOTE(f,v) ((void)0)
#endif
static inline bool xbox_clip_plane_bad(float d)
{
#ifdef XBOX_CLIP_NORMAL_RANGE
    uint32_t bits;
    __builtin_memcpy(&bits,&d,sizeof bits);
    if(__builtin_expect(bits-0x00800000u<0x7f000000u,1)){
        CLIP_NORMAL_NOTE(1,d);return false;
    }
    CLIP_NORMAL_NOTE(0,d);return xbox_clip_plane_bad_literal(d);
#else
    CLIP_NORMAL_NOTE(0,d);return !xbox_Finite32(d)||d<0.0f;
#endif
}
#ifdef RS3D_TEST_CLIP_NORMAL_PROBE
bool RS3D_TEST_CLIP_NORMAL_PROBE(const uint32_t *bits)
{
    float d;__builtin_memcpy(&d,bits,sizeof d);return xbox_clip_plane_bad(d);
}
#endif
#endif

static ClipVertex intersect(const ClipVertex *a,const ClipVertex *b,float da,float db)
{
    const float t=da/(da-db);
    ClipVertex c;
    c.px=a->px+t*(b->px-a->px);
    c.py=a->py+t*(b->py-a->py);
    c.depth=a->depth+t*(b->depth-a->depth);
    c.w=a->w+t*(b->w-a->w);
    c.u=a->u+t*(b->u-a->u); c.v=a->v+t*(b->v-a->v);
    for(unsigned k=0;k<4;++k)c.color[k]=a->color[k]+t*(b->color[k]-a->color[k]);
    c.fog=a->fog+t*(b->fog-a->fog);
    return c;
}

static unsigned quant(float v)
{
    return xbox_QuantizeByte(v);
}

static bool project_position(const ClipVertex *v,D3DTLVERTEX *out)
{
    if(!xbox_Finite32(v->w)||v->w<=0.0f)return false;
    float inv=1.0f/v->w;
    float x=v->px*inv,y=v->py*inv,z=v->depth*inv;
    if(!xbox_Finite32(x)||!xbox_Finite32(y)||!xbox_Finite32(z)||!xbox_Finite32(inv)||
        x<-0.001f||x>XBOX_RASTER_W_EPS||y<-0.001f||y>XBOX_RASTER_H_EPS||z<-0.00001f||z>1.00001f)
        return false;
    D3DTLVERTEX d={.sx=xbox_ClampFinite(x,XBOX_RASTER_WF),
        .sy=xbox_ClampFinite(y,XBOX_RASTER_HF),.sz=xbox_ClampFinite(z,1.0f),
        .rhw=inv,.tu=v->u,.tv=v->v};
    *out=d;
    return true;
}
static bool project(const ClipVertex *v,D3DTLVERTEX *out)
{
    D3DTLVERTEX d;
    if(!project_position(v,&d))return false;
    for(unsigned k=0;k<4;++k)d.color|=(uint32_t)quant(v->color[k])<<(k*8);
    d.specular=(uint32_t)quant(v->fog)<<24;
    *out=d;
    return true;
}

#if defined(RS3D_PRIVATE_INSIDE_POSITION_BODY)
static __attribute__((noinline)) bool xbox_inside_position_body(XboxInsidePositionRun* run,const ModernDraw *d,const ModernVert in[3],
                             D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t *count,uint32_t entry_mx)
#elif defined(XBOX_CLIP_FINITE_RUN)
static __attribute__((noinline)) bool clip_triangle(const ModernDraw *d,const ModernVert in[3],
                             D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t *count,bool known)
#else
bool xbox_ModernClipTriangle(const ModernDraw *d,const ModernVert in[3],
                             D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t *count)
#endif
{
    if(!d||!in||!out||!count||d->clipSpace>1||d->shadowed||d->shiny||
        (d->fog && d->fogZ[3]!=0.0f))return false;
    for(unsigned i=0;i<3;++i)
        if(!xbox_Finite32(in[i].row)||in[i].row>=0.0f ||
            !xbox_Finite32(in[i].tl.sx)||!xbox_Finite32(in[i].tl.sy)||!xbox_Finite32(in[i].tl.sz)||
            !xbox_Finite32(in[i].tl.rhw)||!xbox_Finite32(in[i].tl.tu)||!xbox_Finite32(in[i].tl.tv))
            return false;
    if(!d->clipSpace){
        for(unsigned i=0;i<3;++i)
            if(in[i].tl.rhw<=0.0f||in[i].tl.sz<0.0f||in[i].tl.sz>1.0f)return false;
        for(unsigned i=0;i<3;++i)out[i]=in[i].tl;
#if defined(RS3D_NV2A_CLIP_COUNTS)
        path_count.screen=add_count(path_count.screen,1);
#endif
        XPR_ROUTE(d,in,XPR_SCREEN);
        *count=3;return true;
    }
#ifdef RS3D_TEST_CLIP_RUN_FINITE
    extern void xbox_TestClipFiniteGate(unsigned reused);
#ifdef XBOX_CLIP_FINITE_RUN
    xbox_TestClipFiniteGate(known);
#else
    xbox_TestClipFiniteGate(0);
#endif
#endif
#ifdef XBOX_CLIP_FINITE_RUN
    if(!known)
#endif
    {
        // These are pure integer binary32 checks when reuse is enabled.
        // Geometry, complete admission, FP comparisons and projection still
        // execute for every triangle; no draw value is replaced or memoized.
        for(unsigned i=0;i<4;++i)if(!xbox_Finite32(d->pixel[i]))return false;
        if(!xbox_Finite32(d->depth[0])||!xbox_Finite32(d->depth[1])||
           (d->fog&&(!xbox_Finite32(d->fogZ[0])||!xbox_Finite32(d->fogZ[1]))))return false;
    }
    ClipVertex buf[2][12];unsigned n=3;unsigned current=0;
    for(unsigned i=0;i<3;++i){
        const D3DTLVERTEX *s=&in[i].tl;ClipVertex *v=&buf[0][i];
        v->w=s->rhw; // clip-space form, ModernVert.tl.rhw is w (not reciprocal).
        v->px=s->sx*d->pixel[0]+v->w*d->pixel[1];
        v->py=s->sy*d->pixel[2]+v->w*d->pixel[3];
        v->depth=d->depth[0]>0.0f?d->depth[0]*(v->w-d->depth[1]):s->sz*v->w;
        v->u=s->tu;v->v=s->tv;
#if !defined(RS3D_NV2A_DEFER_CLIP_COLOR) || defined(RS3D_CLIP_REFERENCE)
        for(unsigned k=0;k<4;++k)v->color[k]=(float)((s->color>>(k*8))&255u);
#endif
        v->fog=d->fog?(float)quant(255.0f-(s->sz-d->fogZ[0])*d->fogZ[1]):255.0f;
        if(!xbox_Finite32(v->px)||!xbox_Finite32(v->py)||!xbox_Finite32(v->depth))return false;
    }
    // Most mission triangles are entirely in the original six-plane
    // frustum. The clipping loop would copy the same three vertices six
    // times without any intersections. Preserve the identical project()
    // path and return directly only after the same finite plane tests.
#ifndef RS3D_CLIP_REFERENCE
    bool wholly_inside=true;
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
    XipProbe probes[3];unsigned hits=0;
    if(!run->generation)run->generation=xip_new();
    for(unsigned i=0;i<3;++i)if(xip_find(run->generation,&buf[0][i],entry_mx,probes+i))hits|=1u<<i;
#endif
    for(unsigned i=0;i<3&&wholly_inside;++i)
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
    { if(hits&(1u<<i))continue;
#endif
#if (defined(XBOX_CLIP_NORMAL_RANGE) || defined(RS3D_TEST_CLIP_NORMAL_PROBE)) && defined(__clang__)
#pragma clang loop unroll(full)
#endif
        for(unsigned p=0;p<6;++p){
#if defined(XBOX_CLIP_NORMAL_RANGE) || defined(RS3D_TEST_CLIP_NORMAL_PROBE) || defined(RS3D_PRIVATE_INSIDE_POSITION_BODY)
            // The original unrolled COFF evaluates a plane only after the
            // preceding one admits it. Enforce that provenance even under
            // ordinary Clang FP speculation: an unreached side-plane product
            // can overflow on an otherwise completely rejected primitive.
            // Test-only trace callbacks can induce speculation in the old
            // control too; sequence the traced control but not the ordinary
            // game-shaped reference. Every traced result is checked vs it.
            const ClipVertex *reached=&buf[0][i];
            __asm__ volatile("" : "+r"(reached) :: "memory");
            const float d0=plane(reached,p);
#else
            const float d0=plane(&buf[0][i],p);
#endif
#if defined(XBOX_CLIP_NORMAL_RANGE) || defined(RS3D_TEST_CLIP_NORMAL_PROBE)
            if(xbox_clip_plane_bad(d0)){wholly_inside=false;break;}
#else
            if(!xbox_Finite32(d0)||d0<0.0f){wholly_inside=false;break;}
#endif
        }
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
    }
#endif
    if(wholly_inside){
        D3DTLVERTEX projected[3];
        for(unsigned i=0;i<3;++i){
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
            if(hits&(1u<<i)){
                __builtin_memcpy((void*)(projected+i),xip_table[probes[i].slot].value,16);
                projected[i].tu=buf[0][i].u;projected[i].tv=buf[0][i].v;
            }else
#endif
            if(!project_position(&buf[0][i],&projected[i]))return false;
            // No intersection occurred, so all four channels still are
            // exactly the original 0..255 bytes (quant() is identity on
            // those integers). Fog already went through quant() above.
            // Avoid fifteen redundant clamp/floor operations per triangle.
            projected[i].color=in[i].tl.color;
            projected[i].specular=(uint32_t)buf[0][i].fog<<24;
        }
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
        if(hits!=7u){
            uint32_t post_mx;
            // Force all three actual projected rows to be materialized *before*
            // inspecting raised flags; unrelated flags may only over-restrict.
            __asm__ volatile("stmxcsr %0":"=m"(post_mx):"m"(projected):"memory");
            if(!((entry_mx^post_mx)&~63u))for(unsigned i=0;i<3;++i)
                if(!(hits&(1u<<i)))xip_store(run->generation,probes+i,projected+i,post_mx);
        }
        XIP_NOTE(hits,1);
#endif
        // Commit only after all three projections succeed. Both ranges are
        // ordinary CPU memory; projected is private to this invocation.
#if defined(XBOX_HAVE_INLINE_PROJECTED_COPY)
        _Static_assert(sizeof projected==96,"three unchanged TL vertices");
        __builtin_memcpy_inline(out,projected,sizeof projected);
#else
        memcpy(out,projected,sizeof projected);
#endif
#if defined(RS3D_NV2A_CLIP_COUNTS)
        path_count.inside=add_count(path_count.inside,1);
#endif
        XPR_ROUTE(d,in,XPR_INSIDE);
        *count=3;return true;
    }
#endif
#ifdef RS3D_PRIVATE_INSIDE_POSITION_BODY
    XIP_NOTE(hits,0); /* clipped/empty never seeds; literal six-plane fallback */
#endif
#if defined(RS3D_NV2A_DEFER_CLIP_COLOR) && !defined(RS3D_CLIP_REFERENCE)
    // plane() and the wholly-inside project_position() never read these
    // channels: that path uses the original packed color. Initialize all
    // 12 before the first clipping copy/intersection. Each 0..255 byte is
    // exactly representable in binary32 even under non-default FP modes.
    for(unsigned i=0;i<3;++i){
        const uint32_t color=in[i].tl.color;
        for(unsigned k=0;k<4;++k)buf[0][i].color[k]=(float)((color>>(k*8))&255u);
    }
#endif
#if defined(RS3D_NV2A_CLIP_COUNTS)
    unsigned measured_planes=0,measured_edges=0,measured_cuts=0;
#endif
#if defined(RS3D_NV2A_CLIP_UNCHANGED_PLANE) && !defined(RS3D_CLIP_REFERENCE)
#define XBOX_CLIP_DELAY_PREFIX 1
#endif
    for(unsigned p=0;p<6&&n;++p){
#if defined(RS3D_NV2A_CLIP_COUNTS)
        ++measured_planes;measured_edges+=n;
#endif
        ClipVertex *a=buf[current],*b=buf[current^1];unsigned m=0;
#ifdef XBOX_CLIP_DELAY_PREFIX
        bool changed=false;
#endif
#ifdef RS3D_TEST_CLIP_PLANE_COPY
        unsigned kept=0,writes=0,cuts=0;
#endif
        for(unsigned i=0;i<n;++i){
            const ClipVertex *x=&a[i],*y=&a[(i+1)%n];
            float dx=plane(x,p),dy=plane(y,p);
            if(!xbox_Finite32(dx)||!xbox_Finite32(dy))return false;
            if(dx>=0.0f){
                if(m>=12)return false;
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                ++kept;
#endif
#ifdef XBOX_CLIP_DELAY_PREFIX
                // m is the ORIGINAL output count even when the identical
                // prefix has not yet been copied. No plane or FP test moves.
                if(changed){b[m]=*x;
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                    ++writes;
#endif
                }
                ++m;
#else
                b[m++]=*x;
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                ++writes;
#endif
#endif
            }
#ifdef XBOX_CLIP_DELAY_PREFIX
            else if(!changed){
                // First excluded x. Every preceding edge retained exactly
                // its original x, with no cut. The two buffers never alias.
                if(m)memcpy(b,a,m*sizeof *a);
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                writes+=m;
#endif
                changed=true;
            }
#endif
            if((dx<0.0f&&dy>0.0f)||(dx>0.0f&&dy<0.0f)){
                if(m>=12)return false;
#ifdef XBOX_CLIP_DELAY_PREFIX
                if(!changed){
                    // First cut on an inside-to-outside edge. m includes this
                    // edge's original x, as in the original code above.
                    if(m)memcpy(b,a,m*sizeof *a);
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                    writes+=m;
#endif
                    changed=true;
                }
#endif
                b[m++]=intersect(x,y,dx,dy);
#ifdef RS3D_TEST_CLIP_PLANE_COPY
                ++cuts;
#endif
#if defined(RS3D_NV2A_CLIP_COUNTS)
                ++measured_cuts;
#endif
            }
        }
#ifdef RS3D_TEST_CLIP_PLANE_COPY
        extern void xbox_TestClipPlaneCopy(unsigned,unsigned,unsigned,unsigned,unsigned);
        xbox_TestClipPlaneCopy(p,n,kept,writes,cuts);
#endif
#ifdef XBOX_CLIP_DELAY_PREFIX
        // All original operations kept x and made no cut: b[0..m) would
        // be a byte-exact copy of a[0..n). Continue using a in place.
        if(!changed)continue;
#endif
        n=m;current^=1;
    }
    if(n<3){
#if defined(RS3D_NV2A_CLIP_COUNTS)
        fallback_work(1,measured_planes,measured_edges,measured_cuts);
#endif
        XPR_ROUTE(d,in,XPR_EMPTY);
        *count=0;return true;
    }
    if(n>9)return false;
    D3DTLVERTEX tmp[9];
    for(unsigned i=0;i<n;++i)if(!project(&buf[current][i],&tmp[i]))return false;
    uint32_t m=0;
    for(unsigned i=2;i<n;++i){out[m++]=tmp[0];out[m++]=tmp[i-1];out[m++]=tmp[i];}
#if defined(RS3D_NV2A_CLIP_COUNTS)
    fallback_work(0,measured_planes,measured_edges,measured_cuts);
#endif
    XPR_ROUTE(d,in,XPR_CUT);
    *count=m;return true;
}
#ifdef XBOX_CLIP_FINITE_RUN
bool xbox_ModernClipTriangle(const ModernDraw *d,const ModernVert in[3],
                             D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t *count)
{
    return clip_triangle(d,in,out,count,false);       // standalone always validates
}
bool xbox_ClipTriangleForRun(XboxClipFiniteRun *run,const ModernDraw *d,const ModernVert in[3],
                             D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t *count)
{
    const bool ok=clip_triangle(d,in,out,count,run->validated_draw==d);
    // Cache only a successfully completed world triangle (including its
    // completely clipped result); a failed or screen call creates no proof.
    run->validated_draw=ok&&d->clipSpace?d:NULL;
    return ok;
}
#endif
#endif
