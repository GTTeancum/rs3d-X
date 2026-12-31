// Exact ABI adapters for ordinary imported APIs used by the original code.
#if defined(NXDK)
#include <windows.h>
#include <winmm/timeapi.h>
#include <stdio.h>
#include <wchar.h>
#include <stdint.h>

// Original imported function is stdcall; NXDK's actual clock is cdecl.
DWORD WINAPI rs3d_xbox_import_timeGetTime(void)
{
    return timeGetTime();
}
// Convert the actual 16-byte GUID into the canonical COM representation.
// Original calls use the guest's 16-bit wchar_t ABI and count includes NUL.
int WINAPI rs3d_xbox_import_StringFromGUID2(const void *guid,wchar_t *out,int count)
{
    if(!guid||!out||count<39)return 0;
    const uint8_t *b=guid;
    char s[39];
    unsigned a=(unsigned)b[0]|((unsigned)b[1]<<8)|((unsigned)b[2]<<16)|((unsigned)b[3]<<24);
    unsigned c=(unsigned)b[4]|((unsigned)b[5]<<8),d=(unsigned)b[6]|((unsigned)b[7]<<8);
    int n=snprintf(s,sizeof s,"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
        a,c,d,b[8],b[9],b[10],b[11],b[12],b[13],b[14],b[15]);
    if(n!=38)return 0;
    for(int i=0;i<=n;++i)out[i]=(wchar_t)s[i];
    return n+1;
}
#endif
