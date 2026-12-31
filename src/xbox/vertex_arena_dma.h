// One retained, physically contiguous Original Xbox vertex allocation only.
// NOT a translator for textures, user pointers, or unrelated DMA allocations.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { XBOX_ARENA_PAGE = 4096 };
typedef struct { uintptr_t start; uint32_t bus, bytes; } XboxVertexDmaWindow;
typedef uint32_t (*XboxVertexBusProbe)(const void *address);

// Qualify the entire interval once, without assuming the virtual and physical
// bases are equal. Native Xbox pages are 4 KiB; every page boundary and last
// byte must agree with the allocator's physical-contiguity contract. A failed
// qualification revokes the old window and leaves the original kernel lookup.
static inline bool xbox_VertexDmaOpen(XboxVertexDmaWindow *w,const void *start,
                                      uint32_t bytes,uint32_t limit,XboxVertexBusProbe probe)
{
    if(!w)return false;
    *w=(XboxVertexDmaWindow){0};
    uintptr_t v=(uintptr_t)start;
    if(!v||!bytes||!probe||(uintptr_t)(bytes-1)>UINTPTR_MAX-v)return false;
    uint32_t bus=probe(start);
    if(bus>limit||bytes-1>limit-bus)return false;
    for(uint32_t delta=XBOX_ARENA_PAGE-(uint32_t)(v&(XBOX_ARENA_PAGE-1));delta<bytes;){
        if(probe((const void *)(v+delta))!=bus+delta)return false;
        if(bytes-delta<=XBOX_ARENA_PAGE)break;
        delta+=XBOX_ARENA_PAGE;
    }
    const uintptr_t end=v+bytes-1;
    if(bytes>1&&(end&(XBOX_ARENA_PAGE-1))&&probe((const void *)end)!=bus+bytes-1)return false;
    *w=(XboxVertexDmaWindow){v,bus,bytes};
    return true;
}

// Native draw owns every pointer supplied to this helper. The interval test
// also rejects unexpected future callers and revoked allocations. Unsigned
// pointer subtraction and the constructor's no-wrap invariant permit one
// exact 32-bit bus addition for a previously qualified byte.
static inline bool xbox_VertexDmaAddress(const XboxVertexDmaWindow *w,
                                          const void *p,uint32_t *result)
{
    if(!w||!result)return false;
    uintptr_t offset=(uintptr_t)p-w->start;
    if(offset>=w->bytes)return false;
    *result=w->bus+(uint32_t)offset;
    return true;
}
