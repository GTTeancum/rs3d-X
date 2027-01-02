#pragma once
#include "bgfx_glue/modern.h"
#include "xbox/modern_submit.h"
typedef struct QueueSnap {
    ModernVert *v; ModernDraw *d; u32 n,r,vc,rc,vg,rg,vf,rf,retries,wrong;
} QueueSnap;
typedef struct QueueFns {
    void (*reset)(unsigned); void (*next)(void);
    void (*emit)(const ModernDraw*,const D3DTLVERTEX*,unsigned);
    QueueSnap (*snap)(void);
} QueueFns;
extern const QueueFns queue_reference,queue_candidate;
