#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "xbox/modern_submit.h"
#include "xbox/submit_phase_profile.h"
#include "xbox/projection_reuse_demand.h"

#include "xbox/modern_state.h"
#include "xbox/modern_clip.h"
#include "xbox/clip_run.h"
#include "xbox/inside_position_reuse.h"
#if defined(RS3D_NV2A_CERTIFIED_CLIP_BATCH)
#include "xbox/issued_clip_internal.h"
#endif
#include <string.h>

// A native push-buffer can consume this many vertices in each call.
// Use one static staging arena for the existing serialized HAL executor.
enum { BATCH_VERTS = 4095 };
static D3DTLVERTEX batch[BATCH_VERTS];

#if defined(XBOX_ISSUED_CLIP)
// Private producer. Only flush arms this after the last triangle has been
// committed. The renderer has one serialized owner and never passes this
// CPU array to hardware; no external callback runs while it is armed.
static uint32_t issued_count;

const D3DTLVERTEX *xbox_ModernTakeIssuedClip(uint32_t *n)
{
    const uint32_t issued=issued_count;
    issued_count=0;
    if(!n)return NULL;
    *n=issued;
    return issued ? batch : NULL;
}
#endif

static bool flush(uint32_t *n,const XboxNvState *state,const XboxNvTexture *tex,
                  XboxModernSubmitStats *stats)
{
    if(!*n)return true;
    XSP_OPEN_PACKET(*n);
#if defined(XBOX_ISSUED_CLIP)
    issued_count=*n;
    const bool accepted=xbox_NvDrawIssuedClip(state,tex);
    issued_count=0;
    if(!accepted)return false;
#else
    if(!xbox_NvDrawTL(batch,*n,state,tex))return false;
#endif
    XSP_CLOSE_PACKET();
    XPR_ACTIVE(xbox_pr_reset());
    ++stats->packets;*n=0;
    return true;
}

#ifdef XBOX_PROJECTION_DEMAND
static bool xbox_projection_observed_body(const ModernVert *v,uint32_t count,
#else
bool xbox_ModernSubmitDraws(const ModernVert *v,uint32_t count,
#endif
                            const ModernDraw *draws,uint32_t drawCount,
                            XboxModernTextureResolver resolve,void *context,
                            XboxModernSubmitStats *stats)
{
    if(!stats||(!v&&count)||(!draws&&drawCount))return false;
    XboxModernSubmitStats result={0};
    // Validate run ordering and range, including an overflow-safe check,
    // before any upload or GPU work. Runs from Reserve are contiguous.
    uint32_t first=0;
    for(uint32_t i=0;i<drawCount;++i){
        const ModernDraw *d=&draws[i];
#if !defined(RS3D_NV2A_LEAN_PREFLIGHT)
        XboxNvState state;
#endif
        if(d->first!=first||!d->count||d->count%3||
            first>count||d->count>count-first||
#if defined(RS3D_NV2A_LEAN_PREFLIGHT)
            !xbox_ModernStatePreflight(d,resolve!=NULL))
#else
            !xbox_ModernState(d,&state)||
            ((state.color!=XBOX_NV_VERTEX||state.alpha!=XBOX_NV_VERTEX)&&!resolve))
#endif
            return false;
        first+=d->count;
    }
    if(first!=count)return false;
    for(uint32_t i=0;i<drawCount;++i){
        XSP_OUTER(XSP_STATE);
        const ModernDraw *d=&draws[i];XboxNvState state;
        if(!xbox_ModernState(d,&state))return false;
        const XboxNvTexture *tex=NULL;
        if(state.color!=XBOX_NV_VERTEX||state.alpha!=XBOX_NV_VERTEX){
            tex=resolve(d->texture,context);
            if(!tex||!tex->memory)return false;
            ++result.textureBinds;
        }
#if defined(XBOX_INSIDE_POSITION_REUSE)
        XboxInsidePositionRun mip={0}; /* private after this run's resolver */
#elif defined(XBOX_CLIP_FINITE_RUN)
        // The resolver above may alter a current or later run. Nothing is
        // qualified before it; the proof is private to this draw invocation.
        XboxClipFiniteRun clip_run={0};
#endif
        XPR_ACTIVE(xbox_pr_run(d));
        XSP_OUTER(XSP_CLIP);
        uint32_t n=0;
        for(uint32_t j=0;j<d->count;j+=3){
            D3DTLVERTEX tri[XBOX_MODERN_CLIPPED_MAX];uint32_t m;
            // Clip directly into the still-uncommitted end of this run when
            // even the largest six-plane result fits. Near capacity we cannot
            // decide whether the original would flush until clipping returns.
#if defined(RS3D_SUBMIT_DIRECT_STAGE)
            D3DTLVERTEX *dst = BATCH_VERTS-n>=XBOX_MODERN_CLIPPED_MAX ? batch+n : tri;
#else
            D3DTLVERTEX *dst = tri;
#endif
            XPR_ACTIVE(xbox_pr_arm(d,v+d->first+j));
#if defined(XBOX_INSIDE_POSITION_REUSE)
            // Nothing to reuse in a screen run or a one-triangle reservation;
            // do not even enter the specialized function for either.
            if(!d->clipSpace||d->count==3){
                if(!xbox_ModernClipTriangle(d,v+d->first+j,dst,&m))return false;
            }else if(!xbox_InsidePositionForRun(&mip,d,v+d->first+j,dst,&m))return false;
#elif defined(XBOX_CLIP_FINITE_RUN)
            if(!xbox_ClipTriangleForRun(&clip_run,d,v+d->first+j,dst,&m))return false;
#else
            if(!xbox_ModernClipTriangle(d,v+d->first+j,dst,&m))return false;
#endif
            XPR_ACTIVE(xbox_pr_seen(d,v+d->first+j,dst,m));
            ++result.inputTriangles;
            if(!m){++result.clippedAway;continue;}
            if(m%3||m>XBOX_MODERN_CLIPPED_MAX)return false;
            if(n>BATCH_VERTS-m){
                if(!flush(&n,&state,tex,&result))return false;
#if defined(XBOX_INSIDE_POSITION_REUSE)
                mip.generation=0; /* never through a real external packet */
#elif defined(XBOX_CLIP_FINITE_RUN)
                // NvDrawTL is an externally observable boundary. Do not
                // carry immutable-input qualification through that call.
                clip_run.validated_draw=NULL;
#endif
            }
            // If the tail was too short, keep the original exact flush
            // boundary (including zero-output triangles) and then copy.
#if defined(RS3D_SUBMIT_DIRECT_STAGE)
            if(dst==tri)
#endif
                memcpy(batch+n,tri,m*sizeof *tri);
            n+=m;result.outputTriangles+=m/3;
        }
        if(!flush(&n,&state,tex,&result))return false;
    }
    *stats=result;return true;
}
#ifdef XBOX_PROJECTION_DEMAND
bool xbox_ModernSubmitDraws(const ModernVert *v,uint32_t count,
                            const ModernDraw *draws,uint32_t drawCount,
                            XboxModernTextureResolver resolve,void *context,
                            XboxModernSubmitStats *stats)
{
    xbox_pr_open();
    bool ok=xbox_projection_observed_body(v,count,draws,drawCount,resolve,context,stats);
    xbox_pr_close(ok);return ok;
}
#endif
#endif
