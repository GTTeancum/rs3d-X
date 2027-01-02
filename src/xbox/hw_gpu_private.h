// Project-owned profiling bridge; enabled only for the explicit hardware profiling build.
#pragma once
#if defined(NXDK) && defined(RS3D_XBOX_HW_PROFILE) && RS3D_XBOX_HW_PROFILE
#define XHG_ACTIVE 1
#include <stdint.h>
#include "xbox/hw_profile.h"
enum { XHG_CREATE=1, XHG_UPDATE=2, XHG_FREE=3, XHG_P8=0x100, XHG_OK=0x200, XHG_FRESH=0x400,
       XHG_NATIVE=0x10000, XHG_CONTRACT=0x20000, XHG_ALLOC=0x30000, XHG_ALIGNMENT=0x40000 };
void xbox_HwGpuFenceEnd(uint64_t start);
uint32_t xbox_HwTextureScope(uint32_t material);
void pb_hd_hw_profile_lane(void); // linked ONLY from the correspondingly instrumented HD wrapper
#endif
