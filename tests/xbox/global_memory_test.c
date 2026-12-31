#include "xbox/global_memory.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const unsigned flags[] = {
        GMEM_FIXED, GMEM_MOVEABLE, GMEM_NOCOMPACT | GMEM_NODISCARD,
        GPTR, GMEM_MOVEABLE | GMEM_ZEROINIT
    };
    for (unsigned f = 0; f < sizeof flags / sizeof flags[0]; ++f) {
        for (size_t size = 1; size <= 1024; ++size) {
            HGLOBAL p = GlobalAlloc(flags[f], size);
            assert(p);
            assert(((uintptr_t)p & 15) == 0);
            unsigned char *bytes = GlobalLock(p);
            assert(bytes == p);
            if (flags[f] & GMEM_ZEROINIT) {
                for (size_t i = 0; i < size; ++i)
                    assert(bytes[i] == 0);
            }
            memset(bytes, 0xa5, size);
            assert(GlobalUnlock(p));
            assert(GlobalLock(p) == p);
            for (size_t i = 0; i < size; ++i)
                assert(bytes[i] == 0xa5);
            assert(GlobalFree(p) == NULL);
        }
    }
    assert(GlobalAlloc(0x80000000u, 64) == NULL);
    assert(GlobalAlloc(0, 0) == NULL);
    assert(GlobalAlloc(0, SIZE_MAX) == NULL);
    assert(GlobalLock(NULL) == NULL);
    assert(!GlobalUnlock(NULL));
    assert(GlobalFree(NULL) == NULL);
    puts("5120 allocation cases and six invalid/empty cases passed");
    return 0;
}
