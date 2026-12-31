#pragma once
#if defined(NXDK)
#include <windows.h>

// NXDK exports an ANSI CreateSemaphore without the Windows A suffix.
// Preserve its real object/name/count behavior; do not impersonate success.
#define CreateSemaphoreA CreateSemaphore
#endif
