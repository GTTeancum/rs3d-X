#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "xbox/present_sdk_receipt.h"
typedef struct {uint32_t w,h,color_pitch,z_pitch,color_size,primary_allocation,z_allocation,debug_allocation,extra_buffers,color_count,debug_bus,z_bus,color_fmt,z_fmt;} XboxHdLayout;
bool pb_hd_layout(XboxHdLayout *out);
const uint32_t *pb_hd_slot_cpu(unsigned slot);
bool pb_hd_target(unsigned slot);
int pb_hd_enqueue(unsigned slot); // 1 accepted, 0 real busy, -1 invalid
bool pb_hd_copy_visible(unsigned dst,unsigned src);
void pb_hd_forget(void);
