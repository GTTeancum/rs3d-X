// Opt-in native diagnostics: preceding 30 real flips, no per-triangle clocks.
// All writes are in this backend's single serialized render-owner scope.
#pragma once
#include <stdint.h>
typedef struct XboxRenderDetail {
    uint32_t gather_count,vertices,stride,arena_bytes,arena_peak;
    uint32_t clean,plain,keyed,paletted,mips,material_bytes;
    uint32_t swizzled,linear,upload_bytes,created,destroyed,live_n,live_bytes,live_peak;
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    uint32_t fresh_uploads, fenced_uploads;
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
XboxRenderDetail xbox_RdetailTake(void);
void xbox_RdetailEmit(uint32_t epoch);
