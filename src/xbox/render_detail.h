// Opt-in native diagnostics: preceding 30 real flips, no per-triangle clocks.
// All writes are in this backend's single serialized render-owner scope.
#pragma once
#include <stdint.h>
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
typedef struct XboxTerrainRunDemand {
    uint32_t attempts,accepted,failed,started,extended,same,equal,different,unexpected;
} XboxTerrainRunDemand;
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
typedef struct XboxTerrainSortDemand {
    uint32_t patches,nodes,dropped,forward,backward,interior,hops,compares,peak;
    uint32_t hist[9]; // 0,1,2-3,4-7,8-15,16-31,32-63,64-127,128+
} XboxTerrainSortDemand;
#endif
typedef struct XboxRenderDetail {
    uint32_t gather_count,vertices,stride,arena_bytes,arena_peak;
    uint32_t clean,plain,keyed,paletted,mips,material_bytes;
    uint32_t swizzled,linear,upload_bytes,created,destroyed,live_n,live_bytes,live_peak;
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    uint32_t fresh_uploads, fenced_uploads;
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
    uint32_t show_begins,show_copies,show_finishes,show_retries;
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    uint32_t show_blits,show_old_quads;
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    uint32_t show_waits,show_credits;
#endif
    uint64_t show_pace,show_setup,show_begin_fence,show_copy,show_end_fence,show_queue;
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND)
    uint32_t terrain_patches,terrain_nodes,terrain_key_patches,terrain_key_nodes;
    uint32_t terrain_key_admitted,terrain_key_built,terrain_zero,terrain_one,terrain_two;
#endif
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
    XboxTerrainRunDemand terrain_run;
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
    XboxTerrainSortDemand terrain_sort;
#endif
    uint64_t gather_ticks,prep_ticks,fence_ticks,write_ticks;
} XboxRenderDetail;
uint64_t xbox_RdetailNow(void);
void xbox_RdetailGeometry(uint64_t gather,uint64_t prep,uint32_t vertices,uint32_t stride,uint32_t capacity);
void xbox_RdetailMaterial(unsigned kind,unsigned mips,uint32_t bytes);
void xbox_RdetailResidency(unsigned create,uint32_t bytes);
void xbox_RdetailUpload(unsigned swizzled,uint32_t bytes,uint64_t fence,uint64_t write);
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
void xbox_RdetailFreshUpload(unsigned fresh);
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
// Select only show(front) called by modern_Flip; repaint, shell and mode setup
// must not enter the 30 authored-flip denominator or receive QPC timestamps.
void xbox_RdetailShowScope(unsigned enter);
unsigned xbox_RdetailShowActive(void);
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
void xbox_RdetailShowBlit(unsigned blit);
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
void xbox_RdetailShowPace(unsigned credit);
#endif
void xbox_RdetailShowBegin(uint64_t pace,uint64_t setup,uint64_t fence);
void xbox_RdetailShowCopy(uint64_t ticks);
void xbox_RdetailShowEnd(uint64_t fence,uint64_t queue,uint32_t retries);
#endif
#if defined(RS3D_NV2A_TERRAIN_KEY_DEMAND)
void xbox_RdetailTerrainKeyPatch(uint32_t nodes,unsigned eligible,uint32_t admitted,uint32_t built,unsigned cull_mask);
#endif
#if defined(RS3D_NV2A_TERRAIN_RUN_DEMAND)
void xbox_RdetailTerrainRunPatch(const XboxTerrainRunDemand* patch);
#endif
#if defined(RS3D_NV2A_TERRAIN_SORT_DEMAND)
void xbox_RdetailTerrainSortPatch(const XboxTerrainSortDemand* patch);
#endif
XboxRenderDetail xbox_RdetailTake(void);
void xbox_RdetailEmit(uint32_t epoch);
