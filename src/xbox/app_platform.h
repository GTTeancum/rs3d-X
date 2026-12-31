#pragma once
#if defined(NXDK)
#include <stdbool.h>
#include <stdint.h>

// The original Xbox has a single fullscreen display, not a desktop HWND.
// This interface owns its application lifetime and real quit event.
const char *xbox_AppImagePath(void);
// Twenty real 50 ms TSC samples normalized by the kernel clock; rounded to 5 MHz.
uint32_t xbox_CalibrateCpuMHz(double *unrounded_mhz);
void *xbox_AppOpen(void);
bool xbox_AppShow(void *context);
bool xbox_AppRequestQuit(void *context);
bool xbox_AppWaitForQuit(void *context);
bool xbox_AppClose(void *context);
#endif
