// Isolated native GSYS thread + heap test: the real GSYS entry points use
// a zero-filled synthetic image, not game data or an alternate game boot.
#include <windows.h>
#include <hal/debug.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "gsys/gsys.h"
#include "xbox/gsys_thread.h"

unsigned char re_image[0x007e0274 - 0x005bf000] __asm__("re_image");
extern GsysThread *g_ThreadList;
extern CRITICAL_SECTION g_ThreadCS;
volatile uint32_t xbox_thread_receipt[7];
static volatile LONG entered, stopped;

RE_FUNC(0x005845B0, u8, __stdcall, init_memory, (u32));
RE_FUNC(0x005845F0, u8, __cdecl, end_memory, (void));
RE_FUNC(0x00584B00, u32, __cdecl, free_bytes, (void));
RE_FUNC(0x005887D0, u32, __stdcall, make_thread, (u16, u32, u8, void*));
RE_FUNC(0x005889E0, u8, __stdcall, start_thread, (u32));
RE_FUNC(0x00588A70, u8, __stdcall, delete_thread, (u32));
RE_FUNC(0x00588DF0, GsysMsg*, __stdcall, wait_msg, (u32));

static void fail(const char *what)
{
    debugPrint("GSYS THREAD FIXTURE FAIL: %s\n", what);
    abort();
}

static int __cdecl fixture_log(const char *fmt, ...)
{
    (void)fmt;
    fail("unexpected GSYS error");
    return -1;
}
RE_HOOK(0x00588F60, fixture_log);

static int __cdecl fixture_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(dst, 12, fmt, ap);
    va_end(ap);
    if (n < 0 || n >= 12)
        fail("fixture name overflow");
    return n;
}
RE_HOOK(0x0059E470, fixture_sprintf);

static int __cdecl fixture_priority(u8 p)
{
    if (p != 10)
        fail("unexpected fixture priority");
    return 0; // normal native priority for this one diagnostic
}
RE_HOOK(0x005889A0, fixture_priority);

static s32 __cdecl fixture_unexpected_queue_put(GsysMsgQueue *q, GsysMsg *m, u32 flags, u8 head)
{
    (void)q; (void)m; (void)flags; (void)head;
    fail("fixture must not queue an artificial message");
    return -1;
}
RE_HOOK(0x00588CE0, fixture_unexpected_queue_put);

static DWORD WINAPI fixture_waiter(void *arg)
{
    GsysThread *self = arg;
    // Match the original Win_Update automatic scratch size. A volatile
    // array ensures this really occupies the native worker's stack.
    volatile uint32_t rectangles[625][4];
    uint32_t checksum = 0;
    for (unsigned i = 0; i < 625; ++i)
        for (unsigned j = 0; j < 4; ++j)
            rectangles[i][j] = 4*i+j;
    for (unsigned i = 0; i < 625; ++i)
        for (unsigned j = 0; j < 4; ++j)
            checksum += rectangles[i][j];
    if (checksum != 3123750u)
        fail("native worker stack scratch");
    xbox_thread_receipt[6] = checksum;
    InterlockedIncrement(&entered);
    if (wait_msg(self->id) != NULL || !xbox_ThreadStopRequested(self))
        fail("wake must be a real stop, not a fabricated message");
    InterlockedIncrement(&stopped);
    return 0;
}

int main(void)
{
    const u32 budget = 0x10000;
    xbox_thread_receipt[0] = 0x52535448; // RSTH: actual guest main entered
    // Synthetic names occupy only the two format slots the test uses.
    memcpy((void*)RE_ADDR(0x0063E79C), "TA%08x", 7);
    memcpy((void*)RE_ADDR(0x0063E74C), "TM%08x", 7);
    InitializeCriticalSection(&g_ThreadCS);
    if (!init_memory(budget))
        fail("memory init");

    u32 id = make_thread(8, 0x2000, 10, (void*)fixture_waiter);
    if (!id || !delete_thread(id) || entered || stopped || g_ThreadList)
        fail("suspended worker cancellation");
    xbox_thread_receipt[1] = 1;
    if (free_bytes() != budget)
        fail("suspended worker allocation not reclaimed");

    id = make_thread(8, 0x2000, 10, (void*)fixture_waiter);
    if (!id || !start_thread(id))
        fail("worker start");
    for (unsigned i = 0; entered == 0 && i < 100; ++i)
        Sleep(10);
    if (entered != 1)
        fail("worker did not enter");
    if (!delete_thread(id) || stopped != 1 || g_ThreadList)
        fail("running worker did not join");
    xbox_thread_receipt[2] = (uint32_t)entered;
    xbox_thread_receipt[3] = (uint32_t)stopped;
    xbox_thread_receipt[4] = free_bytes();
    if (free_bytes() != budget || !end_memory())
        fail("running worker allocation not reclaimed");
    DeleteCriticalSection(&g_ThreadCS);
    xbox_thread_receipt[5] = 0x50415353;
    debugPrint("GSYS THREAD NATIVE PASS\n");
    for (;;)
        Sleep(1000);
}
