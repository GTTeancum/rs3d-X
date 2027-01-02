#pragma once
/* Private to the ordered native submitter. Never reused by a standalone clip call. */
#if defined(RS3D_NV2A_INSIDE_POSITION_REUSE) && defined(NXDK) && defined(RE_MODERN_RENDERER)
#if !defined(RS3D_NV2A_COMPACT_QUEUE) || !defined(RS3D_FAST_FINITE) || !defined(RS3D_NV2A_INLINE_FINITE_BITS) || !defined(RS3D_FAST_CLAMP) || !defined(RS3D_NV2A_DEFER_CLIP_COLOR) || defined(RS3D_NV2A_CLIP_RUN_FINITE) || defined(RS3D_NV2A_CLIP_NORMAL_RANGE) || defined(RS3D_NV2A_CLIP_COUNTS) || defined(RS3D_NV2A_PROJECTION_REUSE_DEMAND) || defined(RS3D_CLIP_REFERENCE) || !defined(__SSE__)
#error Inside position reuse requires stock compact/finite-bits/fast-clamp/deferred-color SSE shape, without alternate plane/run or clip observers
#endif
#define XBOX_INSIDE_POSITION_REUSE 1
#include "xbox/modern_clip.h"
typedef struct XboxInsidePositionRun { uint32_t generation; } XboxInsidePositionRun;
bool xbox_InsidePositionForRun(XboxInsidePositionRun*,const ModernDraw*,const ModernVert in[3],D3DTLVERTEX out[XBOX_MODERN_CLIPPED_MAX],uint32_t*count);
#endif
