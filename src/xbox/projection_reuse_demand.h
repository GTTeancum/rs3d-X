#pragma once
// Passive developer build. No source geometry or framebuffer content is logged.
#if defined(RS3D_NV2A_PROJECTION_REUSE_DEMAND) && defined(RS3D_NV2A_PROFILE) && defined(RS3D_NV2A_DETAIL_PROFILE) && defined(RS3D_NV2A_COMPACT_QUEUE)
#define XBOX_PROJECTION_DEMAND 1
#include "bgfx_glue/modern.h"
#include <stdint.h>
enum { XPR_SCREEN, XPR_INSIDE, XPR_EMPTY, XPR_CUT, XPR_ROUTES };
typedef struct XboxProjectionDemand {
    uint32_t submits, sampled, complete, dropped, nested, saturated;
    uint32_t runs, resets, state_changes, route[XPR_ROUTES], world_hist[4], inside_hist[4];
    uint32_t pos_hits,pos_compatible,pos_exact,pos_conflicting,pos_fallback_all3,pos_collisions,pos_hist[4],payload_differ;
    uint32_t corners, raw_hits, compatible, exact, conflicting, fallback_all3, collisions;
} XboxProjectionDemand;
extern unsigned xbox_pr_active;
void xbox_pr_open(void);
void xbox_pr_close(unsigned ok);
void xbox_pr_run(const ModernDraw* d);
void xbox_pr_reset(void);
void xbox_pr_arm(const ModernDraw* d,const ModernVert* in);
void xbox_pr_route(const ModernDraw* d,const ModernVert* in,unsigned route);
void xbox_pr_seen(const ModernDraw* d,const ModernVert* in,const D3DTLVERTEX* out,uint32_t n);
XboxProjectionDemand xbox_pr_take(void);
#define XPR_ACTIVE(fn) do { if(xbox_pr_active){fn;} } while(0)
#define XPR_ROUTE(d,in,tag) XPR_ACTIVE(xbox_pr_route((d),(in),(tag)))
#else
#define XPR_ACTIVE(fn) ((void)0)
#define XPR_ROUTE(d,in,tag) ((void)0)
#endif
