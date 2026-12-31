// re_Log: our own log, rogue_re.log in the game's folder and OutputDebugString.
#include "re/hook.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#ifdef NXDK
#include <xboxkrnl/xboxkrnl.h>
// Guest diagnostic ring: read via emulator monitor without simulating output.
volatile unsigned char xbox_log_ring[65536];
volatile uint32_t xbox_log_position;
static volatile LONG xbox_log_lock;
#endif

static FILE* g_logFile = NULL;

void re_Log(const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    // Some callers end the message with a newline themselves: drop it, so that each message ends with exactly one.
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
    strcat(buf, "\n");

#ifdef NXDK
    while(InterlockedCompareExchange(&xbox_log_lock,1,0)!=0)Sleep(1);
    uint32_t at=xbox_log_position;
    for(size_t i=0;i<len+1;++i)xbox_log_ring[(at+(uint32_t)i)&65535]=buf[i];
    xbox_log_position=at+(uint32_t)len+1;
#endif
    OutputDebugStringA(buf);
    if (!g_logFile) {
#ifdef NXDK
        // The title may be running from read-only D:. Keep a diagnostic
        // log on the console's writable E: volume.
        g_logFile = fopen("E:\\rogue_re.log", "a");
#else
        g_logFile = fopen("rogue_re.log", "a");
#endif
    }
    if (g_logFile) {
        fputs(buf, g_logFile);
        fflush(g_logFile);
    }
#ifdef NXDK
    InterlockedExchange(&xbox_log_lock,0);
#endif
}
