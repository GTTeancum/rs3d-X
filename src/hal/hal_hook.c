// HAL timer hooks (hal/hal_hook.c, 0x0057c700..0x0057c8d0).
//
// The HAL runs a 10 ms multimedia timer. Up to 8 hook functions (g_halHooks) are called from the
// timer thread on every tick (used for the frame-buffer/blit helpers and sound mixing glue).
// The timer callback itself (0057c810) is a bare label in the EXE, not a function Ghidra knows;
// hal_HookInit is replaced here, so it registers our HookTimerProc instead of the original one.
//
// Thread protocol (all kernel objects are in original globals):
//   g_halHookSemaphore  (count 1)  guards the hook table against the timer thread
//   hal_hookquit_event  manual reset, set by hal_HookShutdown
//   hal_hookdone_event  manual reset, set by the callback once it tore the timer down
#include <windows.h>
#ifdef NXDK
#include "xbox/win32_compat.h"
#endif
#include "re/hook.h"
#include "gsys/base.h"
#ifdef NXDK
#include <stdlib.h>
#endif

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));

RE_VAR(0x007907F4, void*[8], g_halHooks);  // void (*)(void)[8]
RE_VAR_DEF(0x007907F4, 0x20, void*[8], g_halHooks);
RE_VAR(0x006D26EC, HANDLE, g_halHookSemaphore);
RE_VAR_DEF(0x006D26EC, 0x4, HANDLE, g_halHookSemaphore);
RE_VAR(0x006D26F0, HANDLE, hal_hookquit_event);
RE_VAR_DEF(0x006D26F0, 0x4, HANDLE, hal_hookquit_event);
#define g_halHookTimerId   RE_GLOBAL(0x006d26f4, u32)
RE_VAR(0x006D26F8, HANDLE, hal_hookdone_event);
RE_VAR_DEF(0x006D26F8, 0x4, HANDLE, hal_hookdone_event);

enum { HAL_MAX_HOOKS = 8 };

#ifndef NXDK
// winmm is already loaded by the game; resolve at run time so the DLL needs no extra import.
typedef UINT(WINAPI* TimeBeginPeriodFn)(UINT);
typedef UINT(WINAPI* TimeKillEventFn)(UINT);
typedef UINT(WINAPI* TimeSetEventFn)(UINT, UINT, void*, DWORD_PTR, UINT);

static HMODULE Winmm()
{
    HMODULE h = GetModuleHandleA("winmm.dll");
    return h ? h : LoadLibraryA("winmm.dll");
}
#else
static HANDLE xbox_hook_thread;

static void xbox_HookFatal(const char *what)
{
    hal_AssertFail(what, "hal_hook.c", 0);
    abort();
}
#endif

// 0057c700: store fn in the first free slot. Returns 1 on success, 0 if the table is full.
u32 __fastcall hal_AddHook(void* fn)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i] == NULL) {
            g_halHooks[i] = fn;
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0057C700, hal_AddHook);

// 0057c730: remove fn (first match).
void __fastcall hal_RemoveHook(void* fn)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i] == fn) {
            g_halHooks[i] = NULL;
            return;
        }
    }
}
RE_HOOK(0x0057C730, hal_RemoveHook);

// 0057c760
void hal_ClearHooks(void)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++)
        g_halHooks[i] = NULL;
}
RE_HOOK(0x0057C760, hal_ClearHooks);

// Replacement for the label at 0057c810 (MSVC __stdcall TIMECALLBACK, 5 args).
static void CALLBACK HookTimerProc(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR)
{
#ifndef NXDK
    if (WaitForSingleObject(hal_hookquit_event, 0) == WAIT_OBJECT_0) {
        // shutdown requested: close the semaphore, stop the periodic timer, signal "done"
        CloseHandle(g_halHookSemaphore);
        ((TimeKillEventFn)GetProcAddress(Winmm(), "timeKillEvent"))(g_halHookTimerId);
        ((TimeBeginPeriodFn)GetProcAddress(Winmm(), "timeEndPeriod"))(10);
        SetEvent(hal_hookdone_event);
        return;
    }
    WaitForSingleObject(g_halHookSemaphore, INFINITE);
#else
    if (WaitForSingleObject(g_halHookSemaphore, INFINITE) != WAIT_OBJECT_0)
        xbox_HookFatal("HAL hook semaphore wait");
#endif
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i])
            ((void (*)(void))g_halHooks[i])();
    }
#ifdef NXDK
    if (!ReleaseSemaphore(g_halHookSemaphore, 1, NULL))
        xbox_HookFatal("HAL hook semaphore release");
#else
    ReleaseSemaphore(g_halHookSemaphore, 1, NULL);
#endif
}

#ifdef NXDK
// Replace the desktop multimedia-timer provider with a real Xbox worker.
// The original callback and the same ten-millisecond period are retained.
// Late callbacks coalesce; we never spin to catch up through missed periods.
static DWORD WINAPI xbox_HookWorker(void *unused)
{
    (void)unused;
    DWORD next = GetTickCount() + 10;
    for (;;) {
        s32 until = (s32)(next - GetTickCount());
        DWORD result = WaitForSingleObject(hal_hookquit_event, until > 0 ? (DWORD)until : 0);
        if (result == WAIT_OBJECT_0)
            break;
        if (result != WAIT_TIMEOUT)
            xbox_HookFatal("HAL hook timer wait");
        HookTimerProc(0, 0, 0, 0, 0);
        next += 10;
        DWORD now = GetTickCount();
        if ((s32)(next - now) <= 0)
            next = now + 10;
    }
    if (!CloseHandle(g_halHookSemaphore))
        xbox_HookFatal("HAL hook semaphore close");
    g_halHookSemaphore = NULL;
    if (!SetEvent(hal_hookdone_event))
        xbox_HookFatal("HAL hook completion event");
    return 0;
}
#endif

// 0057c780: create the events/semaphore and start the 10 ms periodic timer.
void hal_HookInit(void)
{
    hal_hookquit_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (hal_hookquit_event == NULL)
        hal_AssertFail("hal_hookquit_event!=NULL", "hal_hook.c", 0x6c);
    hal_hookdone_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (hal_hookdone_event == NULL)
        hal_AssertFail("hal_hookdone_event!=NULL", "hal_hook.c", 0x6f);
    g_halHookSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL);
#ifdef NXDK
    if (!hal_hookquit_event || !hal_hookdone_event || !g_halHookSemaphore)
        xbox_HookFatal("HAL hook objects");
    DWORD thread_id = 0;
    xbox_hook_thread = CreateThread(NULL, 0, xbox_HookWorker, NULL, 0, &thread_id);
    if (!xbox_hook_thread)
        xbox_HookFatal("HAL hook thread");
    g_halHookTimerId = thread_id;
#else
    HMODULE mm = Winmm();
    ((TimeBeginPeriodFn)GetProcAddress(mm, "timeBeginPeriod"))(10);
    // TIME_PERIODIC (1), 10 ms, resolution 0
    g_halHookTimerId = ((TimeSetEventFn)GetProcAddress(mm, "timeSetEvent"))(10, 0, (void*)&HookTimerProc, 0, 1);
#endif
}
RE_HOOK(0x0057C780, hal_HookInit);

// 0057c890: ask the timer callback to shut down and wait until it has.
void hal_HookShutdown(void)
{
#ifdef NXDK
    if (!xbox_hook_thread || !SetEvent(hal_hookquit_event))
        xbox_HookFatal("HAL hook shutdown request");
    if (WaitForSingleObject(hal_hookdone_event, INFINITE) != WAIT_OBJECT_0 ||
        WaitForSingleObject(xbox_hook_thread, INFINITE) != WAIT_OBJECT_0)
        xbox_HookFatal("HAL hook worker join");
    if (!CloseHandle(xbox_hook_thread) || !CloseHandle(hal_hookquit_event) ||
        !CloseHandle(hal_hookdone_event))
        xbox_HookFatal("HAL hook object close");
    xbox_hook_thread = hal_hookquit_event = hal_hookdone_event = NULL;
    g_halHookTimerId = 0;
#else
    if (!SetEvent(hal_hookquit_event))
        hal_AssertFail("SetEvent(hal_hookquit_event)", "hal_hook.c", 0x7a);
    WaitForSingleObject(hal_hookdone_event, INFINITE);
#endif
}
RE_HOOK(0x0057C890, hal_HookShutdown);
