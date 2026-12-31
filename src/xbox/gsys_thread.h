// Target-specific cooperative stop protocol. Xbox exposes current-thread
// termination, not Win32 TerminateThread on arbitrary thread handles.
#pragma once
#include "gsys/gsys.h"
#include <stdbool.h>

static inline u8 xbox_ThreadState(const GsysThread *t)
{
    return __atomic_load_n(&t->state, __ATOMIC_ACQUIRE);
}

static inline void xbox_ThreadSetState(GsysThread *t, u8 state)
{
    __atomic_store_n(&t->state, state, __ATOMIC_RELEASE);
}

static inline bool xbox_ThreadStopRequested(const GsysThread *t)
{
    return xbox_ThreadState(t) == 0;
}
