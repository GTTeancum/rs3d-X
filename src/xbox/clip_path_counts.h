// Diagnostic for completed calls only. All writes belong to the serialized native
// render owner. A single 30-flip sample is returned/reset by Take; no vertex data.
#pragma once
#include <stdint.h>
typedef struct XboxClipPathCounts {
    uint32_t screen,inside,fallback,empty,planes,edges,cuts;
} XboxClipPathCounts;
XboxClipPathCounts xbox_ClipPathCountsTake(void);
