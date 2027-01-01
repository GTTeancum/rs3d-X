// Private handoff between the serialized clip producer and native receiver.
// Neither function accepts the address or length of a purported valid batch.
#pragma once
// Require the pinned x86 SSE scalar code path and raw finite classifiers.
// Other configurations keep the pre-existing public validator and ABI.
#if defined(NXDK) && defined(RE_MODERN_RENDERER) && defined(RS3D_NV2A_CERTIFIED_CLIP_BATCH) && \
    defined(RS3D_FAST_FINITE) && defined(RS3D_NV2A_INLINE_FINITE_BITS) && \
    defined(__SSE__) && defined(__SSE_MATH__) && !defined(__FAST_MATH__) && !__FINITE_MATH_ONLY__
#include "xbox/nv2a_draw.h"
#define XBOX_ISSUED_CLIP 1
const D3DTLVERTEX *xbox_ModernTakeIssuedClip(uint32_t *count);
bool xbox_NvDrawIssuedClip(const XboxNvState *state,const XboxNvTexture *texture);
#endif
