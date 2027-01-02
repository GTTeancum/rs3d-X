// Included alongside unmodified pinned pbkit.c in a project-only translation
// unit. Never writes SDK sources. 720 direct mode has an exclusive render owner.
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_slots.h"
#include "xbox/hw_gpu_private.h"
#if defined(XHG_ACTIVE)
void pb_hd_hw_profile_lane(void){} // required by profiled HD owner at initialization
#endif
static bool pb_hd_qualified;
bool pb_hd_layout(XboxHdLayout *out){
    pb_hd_qualified=false;
    if(!out||!pb_running||KeGetCurrentIrql()!=PASSIVE_LEVEL)return false;
    VIDEO_MODE vm=XVideoGetMode();
    XboxHdLayout l={pb_FrameBuffersWidth,pb_FrameBuffersHeight,pb_FrameBuffersPitch,pb_DepthStencilPitch,pb_FBSize,pb_FBGlobalSize,pb_DSSize,0,pb_ExtraBuffersCount,pb_FrameBuffersCount,0,pb_DepthStencilAddr&0x03ffffffu,pb_ColorFmt,pb_DepthFmt};
    if(vm.width!=XHD_W||vm.height!=XHD_H||vm.bpp!=32||vm.refresh!=60||pb_ColorFmt!=NV097_SET_SURFACE_FORMAT_COLOR_LE_A8R8G8B8||pb_DepthFmt!=NV097_SET_SURFACE_FORMAT_ZETA_Z24S8||l.w!=XHD_W||l.h!=XHD_H||l.color_pitch!=XHD_PITCH||l.z_pitch!=XHD_PITCH||l.color_size!=XHD_BYTES||l.primary_allocation!=3*XHD_BYTES||l.z_allocation!=XHD_BYTES||l.extra_buffers||l.color_count!=3)return false;
    void *dbg=XVideoGetFB();if(!dbg||!pb_FrameBuffersAddr||!pb_DepthStencilAddr)return false;
    // HAL owns this allocation independently; do not repurpose or free it.
    l.debug_bus=(uint32_t)MmGetPhysicalAddress(dbg);l.debug_allocation=(uint32_t)MmQueryAllocationSize(dbg);
    if(l.debug_allocation!=XHD_BYTES||MmQueryAllocationSize((void*)pb_FrameBuffersAddr)!=l.primary_allocation||MmQueryAllocationSize((void*)pb_DepthStencilAddr)!=l.z_allocation)return false;
    uint32_t b=pb_FrameBuffersAddr&0x03ffffffu,z=l.z_bus,g=l.debug_bus;
    if(!b||!z||!g||(b&16383u)||(z&16383u)||(g&4095u)||b>XHD_LIMIT-(3*XHD_BYTES-1)||z>XHD_LIMIT-(XHD_BYTES-1)||g>0x03ffffffu-(XHD_BYTES-1))return false;
    if(!((b+3*XHD_BYTES<=z||z+XHD_BYTES<=b)&&(b+3*XHD_BYTES<=g||g+XHD_BYTES<=b)&&(g+XHD_BYTES<=z||z+XHD_BYTES<=g)))return false;
    for(unsigned i=0;i<3;++i)if((pb_FBAddr[i]&0x03ffffffu)!=b+i*XHD_BYTES)return false;
    *out=l;pb_hd_qualified=true;return true;
}
const uint32_t *pb_hd_slot_cpu(unsigned s){return pb_hd_qualified&&pb_running&&s<3?(const uint32_t*)pb_FBAddr[s]:NULL;}
static int pb_hd_available(unsigned s,pb_present_ring_receipt *r){
    if(!pb_hd_qualified||s>=3||!pb_get_present_ring_receipt(r)||!xbox_HdShape(r))return -1;
    if(r->debug||!xbox_HdEmpty(r))return 0;
    unsigned selected=xbox_HdScan(r);return selected==XHD_NONE?-1:(selected==s?0:1);
}
bool pb_hd_target(unsigned slot){pb_present_ring_receipt r;if(pb_hd_available(slot,&r)!=1)return false;set_draw_buffer(r.fb_bus[slot]);return true;}
int pb_hd_enqueue(unsigned slot){
    pb_present_ring_receipt r;int ok=pb_hd_available(slot,&r);if(ok!=1)return ok;
    // Same FIFO idle/callback protocol as pb_finished. Explicitly choose this
    // logical picture; do not auto-retarget another physical surface. A later
    // positive owner decision binds the next writable target.
    uint32_t *p=pb_begin();p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_ASK_FOR_IDLE,0);p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_NOP,0);
    p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_WAIT_MAKESPACE,0);p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_PARAMETER_A,slot);
    p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_FIRE_INTERRUPT,PB_FINISHED);pb_end(p);return 1;
}
bool pb_hd_copy_visible(unsigned dst,unsigned src){
    pb_present_ring_receipt r;
    if(src>=3||dst==src||pb_hd_available(dst,&r)!=1||xbox_HdScan(&r)!=src)return false;
    // Exclusive owner; ring is empty, source is read-only scanout and target
    // is neither scanned nor queued. Do not trust FIFO consumption alone.
#if defined(XHG_ACTIVE)
    const uint64_t xhg_start=xbox_HwProfileNow();
#endif
    while(pb_busy()){}pb_wait_until_gr_not_busy();
#if defined(XHG_ACTIVE)
    xbox_HwGpuFenceEnd(xhg_start);
#endif
    memcpy((void*)pb_FBAddr[dst],(const void*)pb_FBAddr[src],XHD_BYTES);
    __asm__ volatile("sfence":::"memory");pb_cache_flush();
    return true;
}
void pb_hd_forget(void){pb_hd_qualified=false;}
