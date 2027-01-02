#pragma once
#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "xbox/nv2a_draw.h"
#include <bgfx/c99/bgfx.h>

// The existing modern texture converter owns numeric handles. Resolve a
// valid handle to the real target texture for render-thread submission.
const XboxNvTexture *xbox_BgfxTexture(uint16_t handle);
#if defined(RS3D_NV2A_NATIVE_INDEX8)
uint16_t xbox_BgfxIndex8Create(uint16_t w,uint16_t h,uint32_t n,uint16_t entries);
bool xbox_BgfxIsIndex8(uint16_t id);
void xbox_BgfxIndex8Upload(uint16_t id,const uint8_t *indices,uint32_t n,const uint8_t *palette,uint16_t entries);
#endif
#if defined(RS3D_NV2A_BORROW_RGBA)
void xbox_BgfxUploadBorrowedRGBA8(uint16_t id,uint16_t width,uint16_t height,
                                  const uint8_t *pixels,uint32_t size);
#endif
#endif
