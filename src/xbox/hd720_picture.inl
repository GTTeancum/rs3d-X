// Included by the native driver after its original FIFO+GR completion helper.
// The sole owner is protected by the existing HAL render/framebuffer locks.
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT) || defined(RS3D_NV2A_PRESENT_CREDIT) || defined(RS3D_NV2A_FINAL_SHOW_BLIT)
#error "Native-HD direct presentation cannot use legacy 480p show protocols"
#endif
#include "xbox/hd720_slots.h"
#include "xbox/hd720_sdk.h"
#include "xbox/hd720_device.h"
static XboxHdSlots howner;
static XboxHdWrite hwrite;
static XboxHdLayout hlayout;
static XboxHdPresentStats hstats;
static bool hfailed,hlast_exact;
static uint32_t hunretired_vbl;
static void hdinc(uint32_t *n){if(*n!=UINT32_MAX)++*n;}
XboxHdPresentStats xbox_NvHdStats(void){return hstats;}
static bool hinit(void){
#if defined(XHG_ACTIVE)
    pb_hd_hw_profile_lane();
#endif
    pb_present_ring_receipt r;
    memset(&howner,0,sizeof howner);memset(&hstats,0,sizeof hstats);hfailed=hlast_exact=false;
    return pb_hd_layout(&hlayout)&&pb_get_present_ring_receipt(&r)&&xbox_HdInit(&howner,&r);
}
static bool hdwait(pb_present_ring_receipt *out){
    if(hfailed||!howner.initialized||!out)return false;
    for(;;){
        if(!pb_get_present_ring_receipt(out)||out->debug){hfailed=true;return false;}
        const unsigned pending=howner.pend_slot;
        const int z=xbox_HdPoll(&howner,out);
        if(z==XHD_BAD){hfailed=true;return false;}
        if(z==XHD_WAIT){
            if(pending!=XHD_NONE)hunretired_vbl=out->vbl;
            pb_wait_for_vbl();continue;
        }
        if(pending!=XHD_NONE){
            // Sampling can be late. Only if narrowed to one exact VBL, or if
            // both IRQ-selection and DPC-retirement observations are directly
            // bracketed, may it label an interval. Never treat a later poll as
            // the time at which the CRT necessarily switched.
            const bool exact=(out->vbl-hunretired_vbl)==1u;
            if(hstats.retired){
                uint32_t n=out->vbl-hstats.last_observed_vbl;
                if(!exact||!hlast_exact||!n||n>=0x80000000u)hdinc(&hstats.unknown);
                else if(n==1)hdinc(&hstats.one);else if(n==2)hdinc(&hstats.two);else hdinc(&hstats.many);
            }
            XHG_DO(++xhg.retired);hdinc(&hstats.retired);hstats.last_bus=out->scanout_bus;hstats.last_observed_vbl=out->vbl;hlast_exact=exact;
        }
        return true;
    }
}
bool xbox_NvHdQuiesce(void){
    pb_present_ring_receipt r;if(!initialized||frame_open||!hdwait(&r))return false;
    finish_gpu();return true;
}
static bool hdclaim(unsigned pic,bool full){
    pb_present_ring_receipt r;XboxHdWrite w;
    if(!hdwait(&r)||xbox_HdPlan(&howner,&r,pic,full,&w)!=XHD_GO||!xbox_HdBegin(&howner,&r,&w))return false;
    hwrite=w;
    if(w.copy){if(!pb_hd_copy_visible(w.dst,w.oldslot)){(void)xbox_HdEnd(&howner,&w,false);hfailed=true;return false;}
        hdinc(&hstats.native_copy);}
    else if(w.dst!=w.oldslot)hdinc(&hstats.whole_remap);
    return true;
}
bool xbox_NvHdShow(unsigned pic){
    if(!initialized||frame_open||pic>=2||!extra_valid[pic])return false;
    pb_present_ring_receipt r;if(!hdwait(&r))return false;
    int q=xbox_HdShowPlan(&howner,&r,pic);
    if(q==2){ // Same visible logical image: prove a distinct new presentation.
        if(!xbox_NvBeginPicture(pic,false,0)||!xbox_NvEndExtra()||!hdwait(&r))return false;
        q=xbox_HdShowPlan(&howner,&r,pic);
    }
    if(q!=XHD_GO)return false;
    const unsigned slot=howner.pic[pic];
    int k=pb_hd_enqueue(slot);
    // No retries on an unexplained foreign queue; exclusive owners cannot
    // race another producer. Never synthesize a successful transaction.
    if(k!=1||!xbox_HdIssued(&howner,&r,pic)){hfailed=true;return false;}
    XHG_DO(++xhg.issued);hdinc(&hstats.issued);hunretired_vbl=r.vbl;hstats.max_pending=1;return true;
}
static bool hdrelease(void){
    pb_present_ring_receipt r;
    if(!hdwait(&r))return false;
    finish_gpu();pb_show_debug_screen();
    if(!pb_get_present_ring_receipt(&r)||r.debug!=1||r.scanout_bus!=hlayout.debug_bus){hfailed=true;return false;}
    pb_hd_forget();howner.initialized=0;return true;
}
