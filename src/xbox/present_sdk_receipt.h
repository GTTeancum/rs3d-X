#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifndef PB_PRESENT_RING_RECEIPT_VERSION
// Optional read-only CPU receipt for pinned NXDK 112f0f4's stock three-slot
// ready queue. A callback admission and a VBlank retirement are different
// events. These modulo-three cursors are NOT standalone generation counters.
// Only a single owner tracking every accepted submission can disambiguate ABA.
// Read from PASSIVE_LEVEL. A stopped instance reports zero observations.
#define PB_PRESENT_RING_RECEIPT_VERSION 1u
typedef struct pb_present_ring_receipt {
    uint32_t version, running, debug, published, retired, back;
    uint32_t ready[3], label[3], fb_bus[3], scanout_bus, vbl;
} pb_present_ring_receipt;
bool pb_get_present_ring_receipt(pb_present_ring_receipt *out);

#endif
