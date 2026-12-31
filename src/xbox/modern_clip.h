#pragma once
#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"

enum { XBOX_MODERN_CLIPPED_MAX = 21 }; // 9 polygon corners after 6 planes
// Convert one original ModernVert triangle to the actual TL ABI. Empty
// accepted output means clipped away; false means unsupported/invalid.
bool xbox_ModernClipTriangle(const ModernDraw *draw, const ModernVert input[3],
                             D3DTLVERTEX output[XBOX_MODERN_CLIPPED_MAX], uint32_t *count);
#endif
