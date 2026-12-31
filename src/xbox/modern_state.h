#pragma once
#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"

// Decode an existing executor draw key. No device mutation on refusal.
bool xbox_ModernState(const ModernDraw *draw, XboxNvState *out);
#if defined(RS3D_NV2A_LEAN_PREFLIGHT)
bool xbox_ModernStatePreflight(const ModernDraw *d, bool resolver_available);
#endif
#endif
