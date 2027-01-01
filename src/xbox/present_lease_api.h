// Private, opt-in NXDK presentation lease. The stock public present stays synchronous.
#pragma once
#if defined(NXDK) && defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
#include <stdint.h>
#include <stdbool.h>
enum { XBOX_LEASE_BEGIN=0, XBOX_LEASE_READ, XBOX_LEASE_TEXTURE, XBOX_LEASE_GAMMA,
 XBOX_LEASE_MODE, XBOX_LEASE_LOCK, XBOX_LEASE_SHUTDOWN, XBOX_LEASE_FRAME_END, XBOX_LEASE_OTHER, XBOX_LEASE_REASONS };
typedef struct XboxFinalLeaseStats {
 uint32_t attempts,fast,sync,drains,early,admitted,retired,handoffs,blocked,scopeEnds,reasons[XBOX_LEASE_REASONS];
 uint32_t active,pending,display,arena,scoped;
} XboxFinalLeaseStats;
void xbox_NvLeaseEnterFrame(void);
void xbox_NvLeaseLeaveFrame(void);
void xbox_NvLeaseBarrier(unsigned reason);
bool xbox_NvShowOwnedFinal(unsigned picture);
XboxFinalLeaseStats xbox_NvLeaseStats(void);
#endif
