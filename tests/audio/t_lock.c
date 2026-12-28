// The lock between the mixer and the threads that start and stop sounds (hwDisableIrq): three threads fight for it.  run_render.sh
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "re/hook.h"
#include "musyx/types.h"
void __cdecl hwDisableIrq(void); void __cdecl hwEnableIrq(void);
RE_VAR(0x006E195C, HANDLE, g_dsMixSemaphore);
#define COUNT_ RE_GLOBAL(0x006E19B0, s32)
static volatile int inside[3], stop; static volatile long broken, mixed, bothIn, loops[2];
static void Work(int n) { for (volatile int i = 0; i < n; i++) {} }
static DWORD WINAPI User(void* p)       // the game's thread (0) and the speech timer's (1)
{
    const int me = (int)(intptr_t)p;
    while (!stop) { hwDisableIrq(); inside[me] = 1; if (inside[2]) broken++; if (inside[!me]) bothIn++; Work(200); inside[me] = 0; hwEnableIrq(); loops[me]++; Work(me ? 4000 : 1500); }
    return 0;
}
static DWORD WINAPI Mixer(void* p)
{
    (void)p;
    while (!stop) { WaitForSingleObject(g_dsMixSemaphore, INFINITE); inside[2] = 1; Work(3000); if (inside[0] || inside[1]) broken++; inside[2] = 0; mixed++; ReleaseSemaphore(g_dsMixSemaphore, 1, NULL); Work(3000); }
    return 0;
}
int main(void)
{
    g_dsMixSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL);
    CreateThread(NULL, 0, User, (void*)0, 0, NULL); CreateThread(NULL, 0, User, (void*)1, 0, NULL); CreateThread(NULL, 0, Mixer, NULL, 0, NULL);
    usleep(1500000);
    stop = 1;
    usleep(50000);
    printf("lock: %ld + %ld times, %ld mixes, %ld collisions, count %d\n", loops[0], loops[1], mixed, broken + bothIn, (int)COUNT_);
    fflush(stdout);
    _exit(broken || bothIn || COUNT_ != 0 || !loops[0] || !loops[1] || !mixed);
}
