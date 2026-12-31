#if defined(NXDK) || defined(RS3D_XBOX_MEMORY_TEST)
#include "xbox/global_memory.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// GSYS uses fixed blocks and stable moveable handles, just like the existing
// standalone host backend. It never asks the platform to actually move a block.
// Preserve the 16-byte block/header alignment independently of the CRT's
// default heap alignment. Unsupported flags and impossible sizes fail closed.
HGLOBAL RS3D_GLOBAL_CALL GlobalAlloc(unsigned int flags, size_t size)
{
    const unsigned int supported =
        GMEM_MOVEABLE | GMEM_NOCOMPACT | GMEM_NODISCARD | GMEM_ZEROINIT;
    if ((flags & ~supported) || size == 0 || size > SIZE_MAX - 15)
        return NULL;
    size_t rounded = (size + 15) & ~(size_t)15;
    void *block = aligned_alloc(16, rounded);
    if (block && (flags & GMEM_ZEROINIT))
        memset(block, 0, rounded);
    return block;
}

void *RS3D_GLOBAL_CALL GlobalLock(HGLOBAL block)
{
    return block;
}

int RS3D_GLOBAL_CALL GlobalUnlock(HGLOBAL block)
{
    // No relocatable state exists; the game's valid handle remains usable.
    return block != NULL;
}

HGLOBAL RS3D_GLOBAL_CALL GlobalFree(HGLOBAL block)
{
    free(block);
    return NULL;
}
#endif
