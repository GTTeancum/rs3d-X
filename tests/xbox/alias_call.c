#include "re/hook.h"

RE_FUNC(0x00001000, int, __cdecl, call_cdecl, (int));
RE_FUNC(0x00002000, int, __stdcall, call_stdcall, (int));
RE_FUNC(0x00003000, int, __fastcall, call_fastcall, (int, int));
RE_FUNC(0x00004000, int, __thiscall, call_thiscall, (int *, int));

volatile int fixture_result;

int __cdecl fixture_entry(void)
{
    int x = 5;
    int sum = call_cdecl(x) + call_stdcall(x) + call_fastcall(x, 6) + call_thiscall(&x, 7);
    fixture_result = sum;
    return sum == 43 && RE_CODE(0x00001000) == (uintptr_t)call_cdecl &&
           RE_CODE(0x00002000) == (uintptr_t)call_stdcall &&
           RE_CODE(0x00003000) == (uintptr_t)call_fastcall &&
           RE_CODE(0x00004000) == (uintptr_t)call_thiscall ? 0 : 1;
}
