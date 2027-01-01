#include "xbox/present_sdk_receipt.h"
// Only a PASSIVE_LEVEL caller from the sole pbkit/render owner may sample.
// The stock Xbox has one CPU. Raising to DISPATCH_LEVEL excludes the ring
// writers in the VBlank and PGRAPH DPCs; the ISR only selects CRT_START and
// schedules a DPC. There is no waiting, allocation, GPU method or MMIO write.
// The scalar CRT read describes one instant while the ring contents are stable;
// it cannot by itself prove a callback or distinguish repeated addresses.
bool pb_get_present_ring_receipt(pb_present_ring_receipt *out)
{
    if (!out || KeGetCurrentIrql() != PASSIVE_LEVEL) return false;
    pb_present_ring_receipt r = {0};
    r.version = PB_PRESENT_RING_RECEIPT_VERSION;
    KIRQL old = KeRaiseIrqlToDpcLevel();
    __asm__ __volatile__ ("" ::: "memory");
    r.running = (uint32_t)pb_running;
    if (pb_running) {
        r.debug = (uint32_t)pb_debug_screen_active;
        r.published = (uint32_t)pb_BackBufferNxt;
        r.retired = (uint32_t)pb_BackBufferNxtVBL;
        r.back = (uint32_t)pb_back_index;
        for (unsigned i = 0; i < 3; ++i) {
            r.ready[i] = (uint32_t)pb_BackBufferbReady[i];
            r.label[i] = (uint32_t)pb_BackBufferIndex[i];
            r.fb_bus[i] = pb_FBAddr[i] & 0x03ffffffu;
        }
        r.scanout_bus = VIDEOREG(PCRTC_START) & 0x03ffffffu;
        r.vbl = pb_vbl_counter;
    }
    __asm__ __volatile__ ("" ::: "memory");
    KfLowerIrql(old);
    *out = r; // no caller-provided memory touched at raised IRQL
    return true;
}

