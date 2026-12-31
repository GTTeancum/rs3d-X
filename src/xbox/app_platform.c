#if defined(NXDK)
#include "xbox/app_platform.h"
#include <windows.h>
#include <hal/video.h>
#include <xboxkrnl/xboxkrnl.h>
#include <string.h>
#include <x86intrin.h>

static struct {
    HANDLE quit;
    VIDEO_MODE initial_mode;
} app;

// HAL_GetAppName copies its command line into an original 252-byte buffer.
// Xbox has no Win32 command line: supply the actual image path when bounded.
const char *xbox_AppImagePath(void)
{
    static char path[252];
    if (!XeImageFileName->Buffer || XeImageFileName->Length == 0 ||
        XeImageFileName->Length >= sizeof path)
        return NULL;
    memcpy(path, XeImageFileName->Buffer, XeImageFileName->Length);
    path[XeImageFileName->Length] = '\0';
    return path;
}

uint32_t xbox_CalibrateCpuMHz(double *unrounded_mhz)
{
    double mhz = 0.0;
    ULONGLONG frequency = KeQueryPerformanceFrequency();
    if (!frequency)
        return 0;
    for (int i = 0; i < 20; ++i) {
        ULONGLONG before = KeQueryPerformanceCounter();
        uint64_t tsc = __rdtsc();
        Sleep(50);
        uint64_t cycles = __rdtsc() - tsc;
        ULONGLONG after = KeQueryPerformanceCounter();
        if (after <= before || !cycles)
            return 0;
        mhz += (double)cycles * (double)frequency /
               ((double)(after - before) * 1000000.0);
    }
    mhz /= 20.0;
    if (!(mhz >= 5.0 && mhz <= 65535.0))
        return 0;
    if (unrounded_mhz)
        *unrounded_mhz = mhz;
    return ((uint32_t)(mhz / 5.0)) * 5;
}

void *xbox_AppOpen(void)
{
    if (app.quit)
        return NULL;
    VIDEO_MODE mode = XVideoGetMode();
    if (mode.width <= 0 || mode.height <= 0) {
        if (!XVideoSetMode(640, 480, 32, REFRESH_DEFAULT))
            return NULL;
        mode = XVideoGetMode();
    }
    if (!XVideoGetFB() || mode.width <= 0 || mode.height <= 0)
        return NULL;
    HANDLE quit = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!quit)
        return NULL;
    app.initial_mode = mode;
    app.quit = quit;
    return &app;
}

bool xbox_AppShow(void *context)
{
    if (context != &app || !app.quit || !XVideoGetFB())
        return false;
    XVideoSetVideoEnable(TRUE);
    return true;
}

bool xbox_AppRequestQuit(void *context)
{
    return context == &app && app.quit && SetEvent(app.quit);
}

bool xbox_AppWaitForQuit(void *context)
{
    return context == &app && app.quit &&
           WaitForSingleObject(app.quit, INFINITE) == WAIT_OBJECT_0;
}

bool xbox_AppClose(void *context)
{
    if (context != &app || !app.quit)
        return false;
    if (!CloseHandle(app.quit))
        return false;
    memset(&app, 0, sizeof app);
    return true;
}
#endif
