// Explicit frontend/mission commits: data is owned by modern_device.c.
// Calling the setter queues an intent and never mutates active raster state.
#pragma once
#include <stdint.h>
#include <stdbool.h>
void xbox_HdSetDomain(bool mission);
bool xbox_HdIsMission(void);
bool xbox_NvHdShow(unsigned logical);
bool xbox_NvHdQuiesce(void);
typedef struct {uint32_t issued,retired,last_bus,last_observed_vbl,one,two,many,unknown,max_pending,native_copy,whole_remap;} XboxHdPresentStats;
XboxHdPresentStats xbox_NvHdStats(void);
