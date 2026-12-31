// Native diagnostic. Uses the real HAL timer entry points, no game data.
#include <windows.h>
#include <hal/debug.h>
#include <stdlib.h>
#include "re/hook.h"
#include "gsys/base.h"

// Only the original timer's data slot is addressed by this component.
unsigned char re_image[0x006d26f4 - 0x005bf000 + sizeof(u32)] __asm__("re_image");

RE_FUNC(0x0057C780, void, __cdecl, start_hooks, (void));
RE_FUNC(0x0057C890, void, __cdecl, stop_hooks, (void));
RE_FUNC(0x0057C700, u32, __fastcall, add_hook, (void*));
RE_FUNC(0x0057C730, void, __fastcall, remove_hook, (void*));

static volatile LONG calls;
volatile uint32_t xbox_timer_receipt[4];

static void tick(void)
{
    InterlockedIncrement(&calls);
}

static void __cdecl fixture_assert(const char *what, const char *file, int line)
{
    debugPrint("HAL TIMER FAIL %s %s %d\n", what, file, line);
    abort();
}
RE_HOOK(0x0059DCF0, fixture_assert);

int main(void)
{
    xbox_timer_receipt[0] = 0x5253544d; // RSTM: actual guest main entered
    for (unsigned pass = 0; pass < 2; ++pass) {
        calls = 0;
        start_hooks();
        if (!add_hook(tick))
            fixture_assert("add", __FILE__, __LINE__);
        Sleep(200);
        remove_hook(tick);
        stop_hooks();
        LONG count = calls;
        if (count == 0)
            fixture_assert("no actual callback", __FILE__, __LINE__);
        Sleep(30);
        if (calls != count)
            fixture_assert("callback after join", __FILE__, __LINE__);
        xbox_timer_receipt[pass + 1] = (uint32_t)count;
        debugPrint("HAL TIMER PASS %u: %ld callbacks\n", pass, count);
    }
    xbox_timer_receipt[3] = 0x50415353; // PASS after both workers joined
    debugPrint("HAL TIMER NATIVE PASS\n");
    for (;;)
        Sleep(1000);
}
