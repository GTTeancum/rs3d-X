// Private native submit/clip interface. Not a cache for independent API calls.
#pragma once
#if defined(NXDK) && defined(RE_MODERN_RENDERER) && defined(RS3D_NV2A_CLIP_RUN_FINITE) && defined(RS3D_FAST_FINITE) && !defined(RS3D_CLIP_REFERENCE)
#define XBOX_CLIP_FINITE_RUN 1
#include "xbox/modern_clip.h"
typedef struct XboxClipFiniteRun { const ModernDraw *validated_draw; } XboxClipFiniteRun;
// Only the serialized submit loop owns this token: start zero after resolving,
// discard before each new run and after any external callback/packet flush.
bool xbox_ClipTriangleForRun(XboxClipFiniteRun *run,const ModernDraw *draw,const ModernVert input[3],
                            D3DTLVERTEX output[XBOX_MODERN_CLIPPED_MAX],uint32_t *count);
#endif
