// Exact ABI adapters for ordinary imported APIs used by the original code.
#if defined(NXDK)
#include <windows.h>
#include <winmm/timeapi.h>

// Original imported function is stdcall; NXDK's actual clock is cdecl.
DWORD WINAPI rs3d_xbox_import_timeGetTime(void)
{
    return timeGetTime();
}
#endif
