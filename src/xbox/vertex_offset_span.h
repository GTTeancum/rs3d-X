// A single first-vertex span in the existing qualified contiguous vertex arena.
// Not a texture translator, physical-address guess or vertex range waiver.
#pragma once
#include "xbox/vertex_arena_dma.h"
static inline bool xbox_VertexDmaSpan(const XboxVertexDmaWindow *w,const void *p,
                                      uint32_t bytes,uint32_t *bus)
{
    if(!w || !p || !bus || !bytes || bytes>w->bytes)return false;
    const uintptr_t v=(uintptr_t)p;
    if(v<w->start)return false;
    const uintptr_t offset=v-w->start;
    if(offset>w->bytes-bytes)return false;
    // Only xbox_VertexDmaOpen publishes the live window. It qualified every
    // page and both virtual/bus ends without wrap. bytes>0 above also rejects
    // its all-zero revoked state. Use a separate witness for every new packet.
    *bus=w->bus+(uint32_t)offset;
    return true;
}
