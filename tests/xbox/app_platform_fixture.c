// Native fullscreen lifecycle and clock diagnostic; no donor data.
#include <windows.h>
#include <hal/video.h>
#include <hal/debug.h>
#include <stdlib.h>
#include <string.h>
#include "xbox/app_platform.h"
#include "re/hook.h"

volatile uint32_t xbox_app_receipt[9];
typedef DWORD (__stdcall *GameTimeFn)(void);
#define game_timeGetTime RE_IMPORT(0x005BF29C, GameTimeFn, timeGetTime, 0)

static void fail(const char *what)
{
    debugPrint("APP PLATFORM FAIL: %s\n", what);
    abort();
}

static DWORD WINAPI signal_quit(void *context)
{
    Sleep(30);
    if (!xbox_AppRequestQuit(context))
        fail("real quit event");
    return 0;
}

int main(void)
{
    xbox_app_receipt[0] = 0x52534150;
    const char *path = xbox_AppImagePath();
    if (!path || !strstr(path, "default.xbe"))
        fail("real XBE image path");
    xbox_app_receipt[1] = (uint32_t)strlen(path);

    double measured = 0.0;
    uint32_t mhz = xbox_CalibrateCpuMHz(&measured);
    if (!mhz || mhz > measured || measured - mhz >= 5.0)
        fail("real clock calibration");
    xbox_app_receipt[2] = mhz;

    for (unsigned pass = 0; pass < 2; ++pass) {
        void *context = xbox_AppOpen();
        if (!context || xbox_AppOpen() != NULL || !xbox_AppShow(context))
            fail("actual display ownership");
        VIDEO_MODE mode = XVideoGetMode();
        if (!XVideoGetFB() || mode.width != 640 || mode.height != 480)
            fail("real stock framebuffer");
        xbox_app_receipt[3] = (uint32_t)mode.width;
        xbox_app_receipt[4] = (uint32_t)mode.height;
        xbox_app_receipt[5] = (uint32_t)mode.bpp;
        HANDLE task = CreateThread(NULL, 0, signal_quit, context, 0, NULL);
        if (!task || !xbox_AppWaitForQuit(context) ||
            WaitForSingleObject(task, INFINITE) != WAIT_OBJECT_0 ||
            !CloseHandle(task) || !xbox_AppClose(context) ||
            xbox_AppRequestQuit(context))
            fail("quit, join and release");
        ++xbox_app_receipt[6];
    }
    DWORD before = game_timeGetTime();
    Sleep(30);
    DWORD elapsed = game_timeGetTime() - before;
    if (elapsed < 20)
        fail("original import clock did not advance");
    xbox_app_receipt[7] = elapsed;
    xbox_app_receipt[8] = 0x50415353;
    debugPrint("APP PLATFORM NATIVE PASS %u MHz\n", mhz);
    for (;;)
        Sleep(1000);
}
