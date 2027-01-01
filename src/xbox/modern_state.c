#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "xbox/modern_state.h"
#include "xbox/raster_size.h"
#include <bgfx/c99/bgfx.h>
#include <string.h>
#include "xbox/scissor_bytes.h"

// The all-runs preflight only validates; actual submission always rechecks
// the current draw and materializes full GPU state. Both use one decoder.
static inline __attribute__((always_inline)) bool decodeState(const ModernDraw *d, XboxNvState *out, bool validate_only)
{
    const uint64_t known = BGFX_STATE_WRITE_MASK | BGFX_STATE_DEPTH_TEST_MASK |
        BGFX_STATE_BLEND_MASK | BGFX_STATE_CULL_MASK;
    const uint32_t sampler_known = BGFX_SAMPLER_U_MASK | BGFX_SAMPLER_V_MASK |
        BGFX_SAMPLER_POINT;
    if (!d || (!validate_only && !out) || (d->state & ~known) || (d->sampler & ~sampler_known) ||
        d->colorSource > XBOX_NV_MODULATE || d->alphaSource > XBOX_NV_MODULATE ||
        d->dropAlpha0 > 1 || d->fog > 1 || d->shadowed || d->shiny ||
        !d->scissor[2] || !d->scissor[3] ||
        d->scissor[0] + d->scissor[2] > XBOX_RASTER_W ||
        d->scissor[1] + d->scissor[3] > XBOX_RASTER_H)
        return false;

    XboxNvState s = {0};
#if defined(NXDK) && defined(RS3D_NV2A_ORIGINAL_DITHER)
    if(d->original_dither>1)return false;
    s.original_dither=d->original_dither!=0;
#endif
    s.color = (XboxNvColorSource)d->colorSource;
    s.alpha = (XboxNvColorSource)d->alphaSource;
    if (d->texture == UINT16_MAX &&
        (s.color != XBOX_NV_VERTEX || s.alpha != XBOX_NV_VERTEX || d->sampler))
        return false;
    if (d->state & BGFX_STATE_WRITE_R) s.rgba_write_mask |= 1;
    if (d->state & BGFX_STATE_WRITE_G) s.rgba_write_mask |= 2;
    if (d->state & BGFX_STATE_WRITE_B) s.rgba_write_mask |= 4;
    if (d->state & BGFX_STATE_WRITE_A) s.rgba_write_mask |= 8;
    s.depth_write = (d->state & BGFX_STATE_WRITE_Z) != 0;

    switch (d->state & BGFX_STATE_DEPTH_TEST_MASK) {
    case BGFX_STATE_DEPTH_TEST_ALWAYS:
    case 0: s.depth = XBOX_NV_DEPTH_OFF; break;
    case BGFX_STATE_DEPTH_TEST_LESS: s.depth = XBOX_NV_DEPTH_LESS; break;
    case BGFX_STATE_DEPTH_TEST_LEQUAL: s.depth = XBOX_NV_DEPTH_LEQUAL; break;
    default: return false;
    }
    switch (d->state & BGFX_STATE_BLEND_MASK) {
    case 0: s.blend = XBOX_NV_BLEND_OFF; break;
    case BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA):
        s.blend = XBOX_NV_BLEND_ALPHA; break;
    case BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE):
        s.blend = XBOX_NV_BLEND_ADD; break;
    default: return false;
    }
    switch (d->state & BGFX_STATE_CULL_MASK) {
    case 0: s.cull = XBOX_NV_CULL_OFF; break;
    case BGFX_STATE_CULL_CW: s.cull = XBOX_NV_CULL_CW; break;
    case BGFX_STATE_CULL_CCW: s.cull = XBOX_NV_CULL_CCW; break;
    default: return false;
    }
    switch (d->sampler & BGFX_SAMPLER_U_MASK) {
    case 0: break;
    case BGFX_SAMPLER_U_CLAMP: s.clamp_u = true; break;
    default: return false;
    }
    switch (d->sampler & BGFX_SAMPLER_V_MASK) {
    case 0: break;
    case BGFX_SAMPLER_V_CLAMP: s.clamp_v = true; break;
    default: return false;
    }
    switch (d->sampler & BGFX_SAMPLER_POINT) {
    case 0: s.linear_filter = true; break;
    case BGFX_SAMPLER_POINT: break;
    default: return false;
    }
    s.alpha_test = d->dropAlpha0 != 0;
    s.fog = d->fog != 0;
    if (s.fog) {
        // ModernDraw stores R | G << 8 | B << 16, NV2A constant is ARGB.
        s.fog_argb = 0xff000000u | ((d->fogColor & 255u) << 16) |
                     (d->fogColor & 0xff00u) | ((d->fogColor >> 16) & 255u);
    }
    if (!validate_only) {
        _Static_assert(sizeof s.scissor==8 && sizeof d->scissor==8,"scissor ABI");
        xbox_CopyScissor(s.scissor,d->scissor);
        *out = s;
    }
    return true;
}

bool xbox_ModernState(const ModernDraw *d, XboxNvState *out)
{
    return decodeState(d, out, false);
}

#if defined(RS3D_NV2A_LEAN_PREFLIGHT)
bool xbox_ModernStatePreflight(const ModernDraw *d, bool resolver_available)
{
    return decodeState(d, NULL, true) && (resolver_available ||
        (d->colorSource == XBOX_NV_VERTEX && d->alphaSource == XBOX_NV_VERTEX));
}
#endif
#endif
