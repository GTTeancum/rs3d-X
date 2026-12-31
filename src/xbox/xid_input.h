#pragma once
#if defined(NXDK) || defined(RS3D_XID_FIXTURE)
#include <stdbool.h>
#include <stdint.h>
#include "gsys/input.h"

typedef struct XboxPadIdentity {
    uint32_t uid;
    uint16_t vendor,product;
    uint8_t port,subtype;
} XboxPadIdentity;
// Translate one completed 20-byte original Xbox gamepad report into the
// existing DirectInput-style game ABI. Invalid reports never produce input.
bool xbox_XidDecode(const uint8_t *bytes,unsigned size,GsysJoystickState *out);
#ifdef NXDK
bool xbox_XidInit(void);
void xbox_XidShutdown(void);
void xbox_XidPoll(void);
unsigned xbox_XidCount(void);
bool xbox_XidIdentity(unsigned index,XboxPadIdentity *out);
bool xbox_XidState(unsigned index,GsysJoystickState *out);
#endif
#endif
