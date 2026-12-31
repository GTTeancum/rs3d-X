#pragma once
#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "bgfx_glue/modern.h"
#include "xbox/nv2a_draw.h"

typedef const XboxNvTexture *(*XboxModernTextureResolver)(uint16_t texture, void *context);
typedef struct XboxModernSubmitStats {
    uint32_t inputTriangles, outputTriangles, clippedAway, packets, textureBinds;
} XboxModernSubmitStats;

// Submit the original executor's ordered runs to an already open native
// frame. The caller owns Begin/Present, texture lifetime and failure policy.
bool xbox_ModernSubmitDraws(const ModernVert *vertices, uint32_t vertexCount,
                            const ModernDraw *draws, uint32_t drawCount,
                            XboxModernTextureResolver resolve, void *context,
                            XboxModernSubmitStats *stats);
#endif
