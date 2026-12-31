#if defined(NXDK)
#include <windows.h>
#include <winmm/timeapi.h>
#include <xboxkrnl/xboxkrnl.h>
#include <stdint.h>
typedef void (WINAPI *TimerFn)(UINT,UINT,DWORD_PTR,DWORD_PTR,DWORD_PTR);
typedef struct Timer {
    volatile LONG used;
    UINT id,period,mode;
    TimerFn fn;
    DWORD_PTR user;
    HANDLE stop,thread;
} Timer;
static Timer timers[4];
static volatile LONG next_id;

static DWORD WINAPI pump(void *ptr)
{
    Timer *t=ptr;
    while(WaitForSingleObject(t->stop,t->period)==WAIT_TIMEOUT){
        t->fn(t->id,0,t->user,0,0);
        if(!(t->mode&1))break;
    }
    return 0;
}
UINT WINAPI rs3d_xbox_import_timeBeginPeriod(UINT ms){return timeBeginPeriod(ms);}
UINT WINAPI rs3d_xbox_import_timeEndPeriod(UINT ms){return timeEndPeriod(ms);}
UINT WINAPI rs3d_xbox_import_timeSetEvent(UINT ms,UINT resolution,void *fn,DWORD_PTR user,UINT mode)
{
    (void)resolution;
    if(!ms||!fn||mode>1)return 0;
    for(unsigned i=0;i<4;++i){
        Timer *t=&timers[i];
        if(InterlockedCompareExchange(&t->used,1,0)!=0)continue;
        t->id=(UINT)InterlockedIncrement(&next_id);
        if(!t->id)t->id=(UINT)InterlockedIncrement(&next_id);
        t->period=ms;t->mode=mode;t->fn=(TimerFn)fn;t->user=user;
        t->stop=CreateEventA(NULL,TRUE,FALSE,NULL);
        t->thread=t->stop?CreateThread(NULL,0,pump,t,0,NULL):NULL;
        if(!t->thread){
            if(t->stop)CloseHandle(t->stop);
            t->stop=NULL;InterlockedExchange(&t->used,0);return 0;
        }
        return t->id;
    }
    return 0;
}
UINT WINAPI rs3d_xbox_import_timeKillEvent(UINT id)
{
    if(!id)return TIMERR_NOCANDO;
    for(unsigned i=0;i<4;++i){
        Timer *t=&timers[i];if(t->id!=id||InterlockedCompareExchange(&t->used,2,1)!=1)continue;
        SetEvent(t->stop);
        if(WaitForSingleObject(t->thread,INFINITE)!=WAIT_OBJECT_0)return TIMERR_NOCANDO;
        CloseHandle(t->thread);CloseHandle(t->stop);t->thread=t->stop=NULL;t->id=0;
        InterlockedExchange(&t->used,0);
        return TIMERR_NOERROR;
    }
    return TIMERR_NOCANDO;
}
#endif
