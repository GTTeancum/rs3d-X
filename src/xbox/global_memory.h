// The bounded GlobalAlloc contract used by the standalone GSYS heap.
#pragma once
#include <stddef.h>

#if defined(NXDK)
#include <windows.h>
typedef HANDLE HGLOBAL;
#define RS3D_GLOBAL_CALL WINAPI
#elif defined(RS3D_XBOX_MEMORY_TEST)
typedef void *HGLOBAL;
#define RS3D_GLOBAL_CALL
#else
#error "Xbox global memory header is target-specific"
#endif

#define GMEM_FIXED 0u
#define GMEM_MOVEABLE 2u
#define GMEM_NOCOMPACT 0x10u
#define GMEM_NODISCARD 0x20u
#define GMEM_ZEROINIT 0x40u
#define GPTR (GMEM_FIXED | GMEM_ZEROINIT)

HGLOBAL RS3D_GLOBAL_CALL GlobalAlloc(unsigned int flags, size_t size);
void *RS3D_GLOBAL_CALL GlobalLock(HGLOBAL block);
int RS3D_GLOBAL_CALL GlobalUnlock(HGLOBAL block);
HGLOBAL RS3D_GLOBAL_CALL GlobalFree(HGLOBAL block);
