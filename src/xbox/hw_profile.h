#pragma once
#include <stdint.h>

#if defined(NXDK) && defined(RS3D_XBOX_HW_PROFILE)
// Render/app thread only. All durations are raw KeQueryPerformanceCounter ticks.
// The device counters are cumulative unless explicitly marked as a high-water or capacity.
typedef struct XboxHwGpuSample {
    uint64_t gpu_wait_ticks,vblank_wait_ticks,arena_wait_ticks;
    uint32_t gpu_waits,vblank_waits,arena_stalls,texture_creates,texture_updates,
             texture_frees,texture_failures,texture_fresh_skips,arena_used_hi,
             arena_capacity,issued,retired;
} XboxHwGpuSample;
void xbox_HwGpuSnapshot(XboxHwGpuSample* out);
uint64_t xbox_HwProfileNow(void);
void xbox_HwProfileGather(uint64_t enter,uint64_t decoded,uint64_t beforeSubmit,
                          uint32_t rows,uint32_t runs,uint32_t refusedCalls,
                          uint32_t refusedRows,uint32_t refusedTriangles);
void xbox_HwProfileSubmit(uint64_t beforeBegin,uint64_t afterBegin,uint64_t afterDraws,
                          uint64_t afterEnd,uint32_t inputTris,uint32_t emittedTris,
                          uint32_t clippedAway,uint32_t packets,uint32_t textureBinds);
// Numeric texture metadata, not game pixels or names. UINT32_MAX = not available.
void xbox_HwTextureEvent(uint32_t tag,uint32_t material,uint32_t width,uint32_t height,
                         uint32_t requested_bytes,uint32_t allocated_bytes);
void xbox_HwProfileMissionBegin(uint32_t level,uint32_t craft);
void xbox_HwProfileLoopBegin(void);
void xbox_HwProfileFrameBegin(void);
void xbox_HwProfileBeforeEndFrame(void);
void xbox_HwProfileFlipBegin(void);
void xbox_HwProfileFlipEnd(void);
void xbox_HwProfileBackendDone(uint32_t result);
void xbox_HwProfileFrameEnd(uint32_t frame,uint32_t mode);
void xbox_HwProfileMissionEnd(void);
void xbox_HwHangarSnapshot(uint32_t out[80]);
#endif
