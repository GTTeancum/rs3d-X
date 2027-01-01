#if defined(RS3D_NV2A_DETAIL_PROFILE)
#include "xbox/render_detail.h"
#include "xbox/submit_phase_profile.h"
#include "xbox/projection_reuse_demand.h"

#if defined(RS3D_NV2A_CLIP_COUNTS)
#include "xbox/clip_path_counts.h"
#endif
#include <limits.h>
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_STATE_CACHE)
#include "xbox/scissor_demand.h"
#endif
#if !defined(RS3D_DETAIL_HOST)
#include <xboxkrnl/xboxkrnl.h>
uint64_t xbox_RdetailNow(void){return KeQueryPerformanceCounter();}
void re_Log(const char *fmt,...);
#endif
#ifdef XBOX_PROJECTION_DEMAND
#include "xbox/projection_reuse_demand.inc"
#endif
#ifdef XBOX_SUBMIT_PHASE_OBSERVER
#include "xbox/submit_phase_meter.inc"
#endif
static XboxRenderDetail s;
static uint32_t add(uint32_t a,uint32_t b){return b>UINT32_MAX-a?UINT32_MAX:a+b;}
void xbox_RdetailGeometry(uint64_t gather,uint64_t prep,uint32_t vertices,uint32_t stride,uint32_t capacity)
{
    s.gather_count=add(s.gather_count,1);s.vertices=add(s.vertices,vertices);
    s.gather_ticks+=gather;s.prep_ticks+=prep;s.stride=stride;
    s.arena_bytes=capacity;if(capacity>s.arena_peak)s.arena_peak=capacity;
}
void xbox_RdetailMaterial(unsigned kind,unsigned mips,uint32_t bytes)
{
    if(!kind){s.clean=add(s.clean,1);return;}
    if(kind==1)s.plain=add(s.plain,1);
    else if(kind==2)s.keyed=add(s.keyed,1);
    else s.paletted=add(s.paletted,1);
    if(mips)s.mips=add(s.mips,1);
    s.material_bytes=add(s.material_bytes,bytes);
}
void xbox_RdetailResidency(unsigned create,uint32_t bytes)
{
    if(create){
        s.created=add(s.created,1);s.live_n=add(s.live_n,1);s.live_bytes=add(s.live_bytes,bytes);
        if(s.live_bytes>s.live_peak)s.live_peak=s.live_bytes;
    }else{
        s.destroyed=add(s.destroyed,1);
        if(s.live_n)s.live_n--;
        s.live_bytes=s.live_bytes<bytes?0:s.live_bytes-bytes;
    }
}
void xbox_RdetailUpload(unsigned swizzled,uint32_t bytes,uint64_t fence,uint64_t write)
{
    if(swizzled)s.swizzled=add(s.swizzled,1);else s.linear=add(s.linear,1);
    s.upload_bytes=add(s.upload_bytes,bytes);s.fence_ticks+=fence;s.write_ticks+=write;
}
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
void xbox_RdetailFreshUpload(unsigned fresh)
{
    if(fresh)s.fresh_uploads=add(s.fresh_uploads,1);
    else s.fenced_uploads=add(s.fenced_uploads,1);
}
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
static unsigned show_scope;
void xbox_RdetailShowScope(unsigned enter){show_scope=enter;}
unsigned xbox_RdetailShowActive(void){return show_scope;}
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
void xbox_RdetailShowBlit(unsigned blit){
    if(!show_scope)return;
    if(blit)s.show_blits=add(s.show_blits,1);else s.show_old_quads=add(s.show_old_quads,1);
}
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
void xbox_RdetailShowPace(unsigned credit){
    if(!show_scope)return;
    if(credit)s.show_credits=add(s.show_credits,1);else s.show_waits=add(s.show_waits,1);
}
#endif
void xbox_RdetailShowBegin(uint64_t pace,uint64_t setup,uint64_t fence)
{
    s.show_begins=add(s.show_begins,1);s.show_pace+=pace;s.show_setup+=setup;s.show_begin_fence+=fence;
}
void xbox_RdetailShowCopy(uint64_t ticks){s.show_copies=add(s.show_copies,1);s.show_copy+=ticks;}
void xbox_RdetailShowEnd(uint64_t fence,uint64_t queue,uint32_t retries)
{
    s.show_finishes=add(s.show_finishes,1);s.show_end_fence+=fence;s.show_queue+=queue;
    s.show_retries=add(s.show_retries,retries);
}
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND)
void xbox_RdetailTerrainKeyPatch(uint32_t nodes,unsigned eligible,uint32_t admitted,uint32_t built,unsigned cull_mask)
{
    s.terrain_patches=add(s.terrain_patches,1);s.terrain_nodes=add(s.terrain_nodes,nodes);
    if(!eligible)return;
    s.terrain_key_patches=add(s.terrain_key_patches,1);s.terrain_key_nodes=add(s.terrain_key_nodes,nodes);
    s.terrain_key_admitted=add(s.terrain_key_admitted,admitted);s.terrain_key_built=add(s.terrain_key_built,built);
    if(!cull_mask)s.terrain_zero=add(s.terrain_zero,1);
    else if(cull_mask==3)s.terrain_two=add(s.terrain_two,1);
    else s.terrain_one=add(s.terrain_one,1);
}
#endif
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
void xbox_RdetailTerrainRunPatch(const XboxTerrainRunDemand* p)
{
    XboxTerrainRunDemand* r=&s.terrain_run;
    r->attempts=add(r->attempts,p->attempts);
    r->accepted=add(r->accepted,p->accepted);
    r->failed=add(r->failed,p->failed);
    r->started=add(r->started,p->started);
    r->extended=add(r->extended,p->extended);
    r->same=add(r->same,p->same);
    r->equal=add(r->equal,p->equal);
    r->different=add(r->different,p->different);
    r->unexpected=add(r->unexpected,p->unexpected);
}
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
void xbox_RdetailTerrainSortPatch(const XboxTerrainSortDemand* p)
{
    XboxTerrainSortDemand* d=&s.terrain_sort;
    d->patches=add(d->patches,p->patches);
    d->nodes=add(d->nodes,p->nodes);
    d->dropped=add(d->dropped,p->dropped);
    d->forward=add(d->forward,p->forward);
    d->backward=add(d->backward,p->backward);
    d->interior=add(d->interior,p->interior);
    d->hops=add(d->hops,p->hops);
    d->compares=add(d->compares,p->compares);
    if(p->peak>d->peak)d->peak=p->peak;
    for(unsigned j=0;j<9;++j)d->hist[j]=add(d->hist[j],p->hist[j]);
}
#endif
XboxRenderDetail xbox_RdetailTake(void)
{
    XboxRenderDetail r=s;
    s=(XboxRenderDetail){.live_n=r.live_n,.live_bytes=r.live_bytes,.live_peak=r.live_bytes};
    return r;
}
#if !defined(RS3D_DETAIL_HOST)
static uint32_t ms(uint64_t ticks,uint64_t frequency)
{
    if(!frequency)return UINT32_MAX;
    uint64_t seconds=ticks/frequency;
    if(seconds>=UINT32_MAX/1000u)return UINT32_MAX;
    return (uint32_t)(seconds*1000u+((ticks%frequency)*1000u)/frequency);
}
void xbox_RdetailEmit(uint32_t epoch)
{
    XboxRenderDetail v=xbox_RdetailTake();
#ifdef XBOX_PROJECTION_DEMAND
    const XboxProjectionDemand pr=xbox_pr_take();
    re_Log("TEST PROJECTION SAMPLE tick %u calls/chosen/good/drop/nested/sat %u %u %u %u %u %u runs/resets/state %u %u %u",
        epoch,pr.submits,pr.sampled,pr.complete,pr.dropped,pr.nested,pr.saturated,pr.runs,pr.resets,pr.state_changes);
    re_Log("TEST PROJECTION ROUTE tick %u screen/inside/empty/cut %u %u %u %u world hist0/1/2/3 %u %u %u %u inside hist0/1/2/3 %u %u %u %u",
        epoch,pr.route[0],pr.route[1],pr.route[2],pr.route[3],pr.world_hist[0],pr.world_hist[1],pr.world_hist[2],pr.world_hist[3],
        pr.inside_hist[0],pr.inside_hist[1],pr.inside_hist[2],pr.inside_hist[3]);
    re_Log("TEST PROJECTION CORNERS tick %u world/raw/compatible/exact/conflict/all3fallback/collisions %u %u %u %u %u %u %u",
        epoch,pr.corners,pr.raw_hits,pr.compatible,pr.exact,pr.conflicting,pr.fallback_all3,pr.collisions);
    re_Log("TEST PROJECTION POSITION tick %u raw/compatible/exact/conflict/all3fallback/collisions/payload %u %u %u %u %u %u %u hist0/1/2/3 %u %u %u %u",
        epoch,pr.pos_hits,pr.pos_compatible,pr.pos_exact,pr.pos_conflicting,pr.pos_fallback_all3,pr.pos_collisions,pr.payload_differ,
        pr.pos_hist[0],pr.pos_hist[1],pr.pos_hist[2],pr.pos_hist[3]);
#endif
    uint64_t hz=KeQueryPerformanceFrequency();
#ifdef XBOX_SUBMIT_PHASE_OBSERVER
    const XboxSubmitPhaseSample q=sp_take();
    // A 30-flip observation above this bound cannot be represented by this
    // compact log record. Flag it unusable, never turn a truncation into data.
    const unsigned invalid=q.invalid||q.total>UINT32_MAX||hz==0||hz>UINT32_MAX;
    re_Log("TEST SUBMIT SAMPLE tick %u eligible/chosen/good/drop %u %u %u %u input/output/runs/packets/vertices %u %u %u %u %u fences/stamps %u %u",
           epoch,q.eligible,q.chosen,q.good,q.drop,q.in,q.out,q.runs,q.packets,q.verts,q.fences,q.stamps);
    re_Log("TEST SUBMIT CLOCK tick %u invalid %u kernelMs %u qpcHz %u total %u pre/state/clip/check/fence/pack/FIFO %u %u %u %u %u %u %u",
           epoch,invalid,q.kernel_ms,(uint32_t)hz,(uint32_t)q.total,(uint32_t)q.q[0],(uint32_t)q.q[1],(uint32_t)q.q[2],(uint32_t)q.q[3],(uint32_t)q.q[4],(uint32_t)q.q[5],(uint32_t)q.q[6]);
#endif
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_STATE_CACHE)
    const XboxScissorDemand sc=xbox_NvTakeScissorDemand();
    re_Log("TEST SCISSOR DEMAND tick %u draws %u resets begin/blit %u %u set unknown/begin/blit/change/same %u %u %u %u %u hit %u",
        epoch,sc.draws,sc.begins,sc.blits,sc.unknown,sc.from_begin,sc.from_blit,sc.changed,sc.same,sc.hits);
#endif
#if defined(RS3D_NV2A_CLIP_COUNTS)
    const XboxClipPathCounts paths=xbox_ClipPathCountsTake();
    re_Log("TEST NV2A CLIP PATHS tick %u completed screen %u inside %u fallback %u empty %u planes %u edges %u cuts %u",
        epoch,paths.screen,paths.inside,paths.fallback,paths.empty,paths.planes,paths.edges,paths.cuts);
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    re_Log("TEST PRESENT BLIT tick %u native/old %u %u",epoch,v.show_blits,v.show_old_quads);
#endif
    re_Log("TEST PRESENT PHASES tick %u begins/copies/queued %u %u %u retries %u ms pace/setup/beginFence/copy/endFence/queue %u %u %u %u %u %u",
        epoch,v.show_begins,v.show_copies,v.show_finishes,v.show_retries,ms(v.show_pace,hz),ms(v.show_setup,hz),
        ms(v.show_begin_fence,hz),ms(v.show_copy,hz),ms(v.show_end_fence,hz),ms(v.show_queue,hz));
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    re_Log("TEST PRESENT CREDIT tick %u waits/credits %u %u",epoch,v.show_waits,v.show_credits);
#endif
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND)
    re_Log("TEST TERRAIN KEY tick %u patches/nodes %u %u eligible/eligibleNodes %u %u admitted/materialized %u %u classes0/1/2 %u %u %u",
        epoch,v.terrain_patches,v.terrain_nodes,v.terrain_key_patches,v.terrain_key_nodes,
        v.terrain_key_admitted,v.terrain_key_built,v.terrain_zero,v.terrain_one,v.terrain_two);
#endif
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
    const XboxTerrainRunDemand* t=&v.terrain_run;
    re_Log("TEST TERRAIN RUN tick %u attempts/accepted/failed %u %u %u started/extended %u %u same/equal/different %u %u %u unexpected %u",
        epoch,t->attempts,t->accepted,t->failed,t->started,t->extended,t->same,t->equal,t->different,t->unexpected);
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
    const XboxTerrainSortDemand* walk=&v.terrain_sort;
    re_Log("TEST TERRAIN SORT tick %u patches/nodes/dropped %u %u %u forward/back/interior %u %u %u hops/comparisons/peak %u %u %u",
        epoch,walk->patches,walk->nodes,walk->dropped,walk->forward,walk->backward,walk->interior,walk->hops,walk->compares,walk->peak);
    re_Log("TEST TERRAIN SORT HIST tick %u bins0/1/2/4/8/16/32/64/128 %u %u %u %u %u %u %u %u %u",
        epoch,walk->hist[0],walk->hist[1],walk->hist[2],walk->hist[3],walk->hist[4],walk->hist[5],walk->hist[6],walk->hist[7],walk->hist[8]);
#endif
    re_Log("TEST CPU GATHER tick %u samples %u vertices %u stride %u lastArenaBytes %u peakArenaBytes %u gatherMs %u preSubmitMs %u",
        epoch,v.gather_count,v.vertices,v.stride,v.arena_bytes,v.arena_peak,ms(v.gather_ticks,hz),ms(v.prep_ticks,hz));
    re_Log("TEST TEXTURE WORK tick %u clean %u dirty plain/key/pal %u %u %u mip %u sourceUploadBytes %u nativeSw/linear %u %u writesBytes %u waitMs %u copyMs %u",
        epoch,v.clean,v.plain,v.keyed,v.paletted,v.mips,v.material_bytes,v.swizzled,v.linear,v.upload_bytes,ms(v.fence_ticks,hz),ms(v.write_ticks,hz));
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    re_Log("TEST TEXTURE INITIAL FILL tick %u fresh %u fenced %u",epoch,v.fresh_uploads,v.fenced_uploads);
#endif
    re_Log("TEST TEXTURE RESIDENCY tick %u create/free %u %u live %u bytes %u peakBytes %u",epoch,v.created,v.destroyed,v.live_n,v.live_bytes,v.live_peak);
}
#endif
#endif
