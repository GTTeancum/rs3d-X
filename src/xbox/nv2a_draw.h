// Bounded original Xbox screen-space primitive: native NV2A, not a CPU preview.
#pragma once
#if defined(NXDK)
#include <stdbool.h>
#include <stdint.h>
#include "gsys/base.h"
#include "dx_glue/dx.h"

typedef enum XboxNvColorSource {
    XBOX_NV_VERTEX = 0, XBOX_NV_TEXTURE = 1, XBOX_NV_MODULATE = 2
} XboxNvColorSource;
typedef enum XboxNvDepth {
    XBOX_NV_DEPTH_OFF = 0, XBOX_NV_DEPTH_LESS = 1, XBOX_NV_DEPTH_LEQUAL = 2
} XboxNvDepth;
typedef enum XboxNvBlend {
    XBOX_NV_BLEND_OFF = 0, XBOX_NV_BLEND_ALPHA = 1, XBOX_NV_BLEND_ADD = 2
} XboxNvBlend;
typedef enum XboxNvCull {
    XBOX_NV_CULL_OFF = 0, XBOX_NV_CULL_CW = 1, XBOX_NV_CULL_CCW = 2
} XboxNvCull;
typedef struct XboxNvTexture {
    void *memory;
    uint32_t width, height, pitch;
    bool swizzled;
#if defined(RS3D_NV2A_NATIVE_INDEX8)
    bool indexed8; // takes existing padding on the native i386 ABI
#endif
} XboxNvTexture;
#if defined(RS3D_NV2A_NATIVE_INDEX8)
typedef struct {uint32_t live,created,freed,uploads,original_pages,index_pages,peak_saved_pages;} XboxIndex8Stats;
XboxIndex8Stats xbox_NvIndex8Stats(void);
bool xbox_NvIndex8Create(XboxNvTexture *t,uint32_t w,uint32_t h,uint32_t source_bytes,uint32_t entries);
bool xbox_NvIndex8Update(XboxNvTexture *t,const uint8_t *indices,uint32_t n,const uint8_t *palette,uint32_t entries);
#endif
typedef struct XboxNvState {
    XboxNvColorSource color, alpha;
    XboxNvDepth depth;
    XboxNvBlend blend;
    XboxNvCull cull;
    uint8_t rgba_write_mask; // R=1,G=2,B=4,A=8
    bool depth_write, linear_filter, clamp_u, clamp_v, alpha_test, fog;
#if defined(NXDK) && defined(RS3D_NV2A_ORIGINAL_DITHER)
    bool original_dither; // occupies existing pre-fog_argb padding on the Xbox ABI
#endif
    uint32_t fog_argb;
    uint16_t scissor[4]; // pixel x, y, width, height (nonempty)
} XboxNvState;

// 640x480 stock-memory target. Ownership is single render-thread only.
bool xbox_NvInit(void);
// Reserve one independent game back picture before pbkit initialization.
bool xbox_NvInitWithExtra(void);
bool xbox_NvInitPictures(void);
bool xbox_NvBeginDisplay(void);
#if defined(RS3D_NV2A_PRESENT_CREDIT)
// Read-only cumulative observed waits/credits and successful enqueues, never a
// display acknowledgment or an input to the pacing decision.
typedef struct XboxNvPaceReceipt {uint32_t credits,waits,queued,tracking;} XboxNvPaceReceipt;
XboxNvPaceReceipt xbox_NvPaceReceipt(void);
#endif
bool xbox_NvBeginPicture(unsigned picture, bool clear, uint32_t clear_argb);
bool xbox_NvCopyPictureToBack(unsigned picture);
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
// Narrow entry used only by the final display pass. Ordinary copies retain the 3D path.
bool xbox_NvCopyForFinalShow(unsigned picture);
typedef struct XboxNvBlitReceipt {uint32_t copies,fallbacks;} XboxNvBlitReceipt;
XboxNvBlitReceipt xbox_NvBlitReceipt(void);
#endif
const uint32_t *xbox_NvReadPicture(unsigned picture, uint32_t *pitch);
bool xbox_NvShutdown(void);
bool xbox_NvBegin(uint32_t clear_argb);
bool xbox_NvDrawTL(const D3DTLVERTEX *vertices, uint32_t count,
                   const XboxNvState *state, const XboxNvTexture *texture);
bool xbox_NvBeginExtra(uint32_t clear_argb);
bool xbox_NvEndExtra(void);
bool xbox_NvCopyExtraToBack(void);
bool xbox_NvPresent(void);
// Borrowed read-only pointers, valid until the next mutation/rotation.
const uint32_t *xbox_NvReadExtra(uint32_t *pitch);
const uint32_t *xbox_NvReadPresented(uint32_t *pitch);
const uint32_t *xbox_NvReadBack(uint32_t *pitch);
bool xbox_NvTextureCreate(XboxNvTexture *texture, uint32_t width, uint32_t height,
                          const uint8_t *rgba, uint32_t source_pitch);
bool xbox_NvTextureUpdate(XboxNvTexture *texture, uint32_t x, uint32_t y,
                          uint32_t width, uint32_t height, const uint8_t *rgba,
                          uint32_t source_pitch);
void xbox_NvTextureDestroy(XboxNvTexture *texture);
#endif
