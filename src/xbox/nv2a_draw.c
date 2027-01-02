#if defined(NXDK)
#include "xbox/nv2a_draw.h"
#include "xbox/raster_size.h"
#if defined(RS3D_NV2A_NATIVE_INDEX8)
#include "xbox/native_index8.h"
#endif
#include "xbox/submit_phase_profile.h"

#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include <math.h>
#include "xbox/float_bits.h"
#if defined(RS3D_NV2A_CERTIFIED_CLIP_BATCH)
#include "xbox/issued_clip_internal.h"
#if defined(XBOX_ISSUED_CLIP)
#include "xbox/issued_clip_checks.h"
#endif
#endif
#if defined(NXDK) && defined(RS3D_NV2A_DETAIL_PROFILE)
#include "xbox/render_detail.h"
#endif
#if defined(RS3D_NV2A_TEXTURE_CLEAR_WORDS)
#include "xbox/texture_clear_words.h"
#endif
#if defined(RS3D_NV2A_MORTON_UPLOAD)
#include "xbox/morton_upload.h"
#endif
#if defined(RS3D_NV2A_ARENA_DMA)
#include "xbox/vertex_arena_dma.h"
_Static_assert(PAGE_SIZE==XBOX_ARENA_PAGE,"Xbox DMA page size");
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
#include "xbox/present_credit.h"
#endif
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
#include "xbox/final_show_packet.h"
// Same pbkit-owned raster format used by pbkit_draw.c in pinned NXDK.
extern unsigned int pb_ColorFmt;
_Static_assert(XBOX_SHOW_FMT3D==NV097_SET_SURFACE_FORMAT_COLOR_LE_A8R8G8B8,"stock 3D A8R8G8B8");
_Static_assert(XBOX_SHOW_LIMIT==(uint32_t)MAXRAM+1,"pinned DMA3 aperture");
static bool final_blit_ready,final_blit_eligible;
static XboxNvBlitReceipt final_receipt;
static void final_count(uint32_t *v){if(*v!=UINT32_MAX)++*v;}
XboxNvBlitReceipt xbox_NvBlitReceipt(void){return final_receipt;}
#endif
#if defined(RS3D_NV2A_OFFSET_SPAN) && defined(RS3D_NV2A_STATE_CACHE) && defined(RS3D_NV2A_PACKET_BATCH) && defined(RS3D_NV2A_ARENA_DMA)
#define XBOX_VERTEX_OFFSET_PACKET 1
#include "xbox/vertex_offset_span.h"
#endif
#include <stddef.h>
#include <string.h>
#include "xbox/scissor_bytes.h"
#if defined(RS3D_NV2A_REUSE_RASTER_SCISSOR) && defined(RS3D_NV2A_STATE_CACHE)
#include "xbox/draw_key_equal.h"
#endif

// Native vertex program consumes post-transform XYZ (in screen/depth units),
// homogeneous W, float RGBA, and linear-rectangle texel coordinates.
typedef struct NativeVertex {
#if defined(RS3D_NV2A_PACKED_VERTEX)
    float position[4];
    uint32_t color;
#if defined(RS3D_NV2A_COMPACT_NATIVE_UV)
    float tex[2];
#else
    float tex[4];
#endif
    uint32_t fog;
#else
    float position[4], color[4], tex[4], fog[4];
#endif
} NativeVertex;
#if defined(RS3D_NV2A_PACKED_VERTEX)
#if defined(RS3D_NV2A_COMPACT_NATIVE_UV)
// Native floating attr9 fetch with two components supplies (u,v,0,1). The
// shader remains the original four-instruction pass-through; never change
// UV math, filtering, coordinate normalization or component order.
_Static_assert(sizeof(NativeVertex)==32 && offsetof(NativeVertex,position)==0 &&
    offsetof(NativeVertex,color)==16 && offsetof(NativeVertex,tex)==20 &&
    offsetof(NativeVertex,fog)==28,"compact native vertex DMA layout");
#define NV_TEX_SIZE 2
#else
_Static_assert(sizeof(NativeVertex)==40,"packed NV2A vertex stride");
#define NV_TEX_SIZE 4
#endif
#define NV_COLOR_FORMAT NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_UB_D3D
#else
#define NV_COLOR_FORMAT NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F
#define NV_TEX_SIZE 4
#endif
enum { VERTICES_PER_DRAW = 4095, VERTEX_ARENA = VERTICES_PER_DRAW * 4,
       NV2A_ADDRESS_LIMIT = 0x03ffb000 };
static NativeVertex *vertices_gpu;
static uint32_t vertex_capacity,vertex_used;

#include "xbox/hw_gpu_private.h"
#if defined(XHG_ACTIVE)
// Same serialized render/platform owner as the native descriptor and vertex cursor.
static XboxHwGpuSample xhg;
static uint32_t xhg_material=UINT32_MAX;
static void xhg_delta(uint64_t *sum,uint64_t a,uint64_t b){
    // All-ones is explicitly invalid, never an enormous apparent GPU delay.
    if(*sum==UINT64_MAX||b<a||b-a>UINT64_MAX-*sum){*sum=UINT64_MAX;return;}
    *sum+=b-a;
}
void xbox_HwGpuFenceEnd(uint64_t a){
    const uint64_t b=xbox_HwProfileNow();++xhg.gpu_waits;xhg_delta(&xhg.gpu_wait_ticks,a,b);
}
static uint32_t xhg_vbl(void){
    const uint64_t a=xbox_HwProfileNow();const uint32_t r=pb_wait_for_vbl();
    const uint64_t b=xbox_HwProfileNow();++xhg.vblank_waits;xhg_delta(&xhg.vblank_wait_ticks,a,b);return r;
}
// All subsequent direct platform calls, including the inlined HD ownership
// and legacy present leaves, go to the SAME original SDK call above exactly once.
#define pb_wait_for_vbl() xhg_vbl()
void xbox_HwGpuSnapshot(XboxHwGpuSample *out){if(out){*out=xhg;out->arena_capacity=vertex_capacity;}}
uint32_t xbox_HwTextureScope(uint32_t m){uint32_t saved=xhg_material;xhg_material=m;return saved;}
static void xhg_tex(uint32_t tag,uint32_t w,uint32_t h,uint32_t req,uint32_t actual){
    if(!(tag&XHG_OK))++xhg.texture_failures;
    else if((tag&255u)==XHG_CREATE)++xhg.texture_creates;
    else if((tag&255u)==XHG_UPDATE){++xhg.texture_updates;if(tag&XHG_FRESH)++xhg.texture_fresh_skips;}
    else if((tag&255u)==XHG_FREE)++xhg.texture_frees;
    xbox_HwTextureEvent(tag,xhg_material,w,h,req,actual);
}
#define XHG_DO(x) do{x;}while(0)
#define XHG_TEX(...) xhg_tex(__VA_ARGS__)
#define XHG_FAIL(...) do{xhg_tex(__VA_ARGS__);return false;}while(0)
#else
#define XHG_DO(x) ((void)0)
#define XHG_TEX(...) ((void)0)
#define XHG_FAIL(...) return false
#endif

#if defined(RS3D_NV2A_ARENA_DMA)
static XboxVertexDmaWindow vertex_dma;
#endif
static bool initialized, frame_open, extra_valid[2];
static unsigned extra_count;
static int target = -1;
static const uint32_t *presented;
static uint32_t live_textures;
#if defined(RS3D_NV2A_NATIVE_INDEX8)
_Static_assert(sizeof(XboxNvTexture)==20,"Xbox native descriptor remains 20 bytes");
_Static_assert(PAGE_SIZE==4096,"physical page accounting");
static XboxIndex8Stats p8stats;
static void p8inc(uint32_t *x){if(*x!=UINT32_MAX)++*x;}
XboxIndex8Stats xbox_NvIndex8Stats(void){return p8stats;}
#endif
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
// A single-use witness for this render owner's latest contiguous allocation.
// Never track bindings: any accepted draw (even an unrelated one) revokes it.
// Nulling the owner alone invalidates the pair; stale addresses are never followed.
static const XboxNvTexture *fresh_owner;
static XboxNvTexture fresh_descriptor;
#endif

// The platform is the sole owner of the NV2A packet stream within a
// target lifetime. Never cache texture binding: SET_TEXTURE_OFFSET and
// control writes may participate in visibility after a memory update.
#if defined(RS3D_NV2A_STATE_CACHE)
static XboxNvState previous_state;
static bool draw_state_valid, vertex_format_valid;
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_DETAIL_PROFILE)
#include "xbox/scissor_demand.h"
static XboxScissorTracker scissor_tracker;
XboxScissorDemand xbox_NvTakeScissorDemand(void){return xbox_ScissorTake(&scissor_tracker);}
#endif
static bool same_pixel_program(const XboxNvState *a,const XboxNvState *b)
{
    return a->color==b->color && a->alpha==b->alpha && a->fog==b->fog &&
           (!a->fog || a->fog_argb==b->fog_argb);
}
static bool same_raster_state(const XboxNvState *a,const XboxNvState *b)
{
#if defined(NXDK) && defined(RS3D_NV2A_ORIGINAL_DITHER)
    if(a->original_dither!=b->original_dither)return false;
#endif
    return a->cull==b->cull && a->alpha_test==b->alpha_test &&
           a->depth==b->depth && a->depth_write==b->depth_write &&
           a->rgba_write_mask==b->rgba_write_mask && a->blend==b->blend &&
           xbox_EqualScissor(a->scissor,b->scissor);
}
#endif

#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
#if defined(RS3D_NV2A_SERIAL) || defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD) || defined(RS3D_NV2A_PRESENT_CREDIT) || defined(RS3D_NV2A_FINAL_SHOW_BLIT)
#error "Deferred authored present requires the ordinary final quad, original vblank and native texture barriers"
#endif
#include "xbox/present_lease_runtime.inl"
#endif

static void finish_gpu(void)
{
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    fresh_owner = NULL;
#endif
#if defined(XHG_ACTIVE)
    const uint64_t xhg_fence_start=xbox_HwProfileNow();
#endif
    while (pb_busy()) {}
    pb_wait_until_gr_not_busy();
    XHG_DO(xbox_HwGpuFenceEnd(xhg_fence_start));
    // Both FIFO consumption and raster completion are established. Every
    // queued draw's vertex slice can now be reused.
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    lreceipt_after_raw_fence(); // completion of FIFO/GR alone is not a callback receipt
#endif
    vertex_used=0;
}

#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
#include "xbox/hd720_picture.inl"
#endif

static uint32_t physical(const void *p)
{
    return (uint32_t)MmGetPhysicalAddress((void*)p);
}

#if defined(RS3D_NV2A_PRESENT_CREDIT)
static XboxPaceState pace_state;
static XboxNvPaceReceipt pace_receipt;
static void pace_inc(uint32_t *n){if(*n!=UINT32_MAX)++*n;}
static uint32_t pace_back(void){
    void *p=pb_back_buffer();return p?physical(p):0;
}
static XboxPaceScan pace_scan(void){
    // Read-only CRT scanout (not XVideoGetFB, not the last submitted pointer).
    // PCRTC_START is at 0x00600800. Match the pinned SDK's ISR/DPC mask.
    uint32_t first=pb_get_vbl_counter();
    uint32_t crt=VIDEOREG(0x00600800u)&0x03ffffffu;
    uint32_t last=pb_get_vbl_counter();
    return (XboxPaceScan){last,crt,first==last};
}
static void pace_back_display(bool authored_copy)
{
    if(pace_state.valid){
        if(xbox_PaceTake(&pace_state,authored_copy,pace_back(),pace_scan())){
            pace_inc(&pace_receipt.credits);
#if defined(RS3D_NV2A_PRESENT_PHASES)
            xbox_RdetailShowPace(1);
#endif
            return;
        }
    }
    // Original wait in every unproven, generic-clear, first or unknown case.
    pb_wait_for_vbl();pace_inc(&pace_receipt.waits);
#if defined(RS3D_NV2A_PRESENT_PHASES)
    xbox_RdetailShowPace(0);
#endif
    if(pace_state.valid)xbox_PaceObserve(&pace_state,pace_scan());
}
XboxNvPaceReceipt xbox_NvPaceReceipt(void){
    XboxNvPaceReceipt r=pace_receipt;r.tracking=pace_state.valid;return r;
}
#endif

static void upload_vertex_program(void)
{
    static const uint32_t code[] = {
#include "tl_vs.inl"
    };
    uint32_t *p = pb_begin();
    p = pb_push1(p, NV097_SET_TRANSFORM_PROGRAM_START, 0);
    p = pb_push1(p, NV097_SET_TRANSFORM_EXECUTION_MODE,
                 NV097_SET_TRANSFORM_EXECUTION_MODE_MODE_PROGRAM |
                 (NV097_SET_TRANSFORM_EXECUTION_MODE_RANGE_MODE_PRIV << 2));
    p = pb_push1(p, NV097_SET_TRANSFORM_PROGRAM_CXT_WRITE_EN, 0);
    p = pb_push1(p, NV097_SET_TRANSFORM_PROGRAM_LOAD, 0);
    pb_end(p);
    for (size_t i = 0; i < sizeof code / sizeof code[0]; i += 4) {
        p = pb_begin();
        pb_push(p++, NV097_SET_TRANSFORM_PROGRAM, 4);
        memcpy(p, code + i, 4 * sizeof *p);
        p += 4;
        pb_end(p);
    }
}

static void pixel_program(XboxNvColorSource color, XboxNvColorSource alpha, bool fog, uint32_t fog_argb)
{
    uint32_t *p = pb_begin();
    // A color-only fp20 program does not emit texture-stage commands.
    // Clear the previous program before selecting any new combiner.
    p = pb_push1(p, NV097_SET_SHADER_STAGE_PROGRAM, 0);
    p = pb_push1(p, NV097_SET_SHADER_OTHER_STAGE_INPUT, 0);
    p = pb_push1(p, NV097_SET_SPECULAR_ENABLE, fog);
    // Independent original texture-stage RGB and alpha equations.
    if (!fog) {
        switch (color * 3 + alpha) {
        case 0:
#include "tl_vertex.inl"
            break;
        case 1:
#include "tl_ca01.inl"
            break;
        case 2:
#include "tl_ca02.inl"
            break;
        case 3:
#include "tl_ca10.inl"
            break;
        case 4:
#include "tl_texture.inl"
            break;
        case 5:
#include "tl_ca12.inl"
            break;
        case 6:
#include "tl_ca20.inl"
            break;
        case 7:
#include "tl_ca21.inl"
            break;
        case 8:
#include "tl_modulate.inl"
            break;
        }
    } else {
        switch (color * 3 + alpha) {
        case 0:
#include "tl_fog00.inl"
            break;
        case 1:
#include "tl_fog01.inl"
            break;
        case 2:
#include "tl_fog02.inl"
            break;
        case 3:
#include "tl_fog10.inl"
            break;
        case 4:
#include "tl_fog11.inl"
            break;
        case 5:
#include "tl_fog12.inl"
            break;
        case 6:
#include "tl_fog20.inl"
            break;
        case 7:
#include "tl_fog21.inl"
            break;
        case 8:
#include "tl_fog22.inl"
            break;
        }
        // Cg uses COMBINER_STAGE_CONST0 for each participating stage.
        for (unsigned i=0; i<8; ++i)
            p = pb_push1(p, NV097_SET_COMBINER_FACTOR0 + i*4, fog_argb);
    }
    pb_end(p);
}

static bool init(unsigned extras)
{
    if (initialized)
        return false;
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    // Title has two logical pictures, not two extra 720p allocations.
    // Other initialization APIs are the separate 480 comparison/fixtures.
    if(extras!=2 || !XVideoSetMode(XBOX_RASTER_W,XBOX_RASTER_H,32,60))return false;
    pb_extra_buffers(0);
#else
    if (!XVideoSetMode(640, 480, 32, REFRESH_DEFAULT))
        return false;
    pb_extra_buffers(extras);
#endif
    if (pb_init() != 0)
        return false;
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    if(!hinit()){pb_show_debug_screen();pb_kill();pb_hd_forget();return false;}
#endif
#ifdef RS3D_NV2A_SERIAL
    vertex_capacity=VERTICES_PER_DRAW;
#else
    vertex_capacity=VERTEX_ARENA;
#endif
    vertices_gpu = MmAllocateContiguousMemoryEx(sizeof *vertices_gpu * vertex_capacity,
        0, NV2A_ADDRESS_LIMIT, 0, PAGE_READWRITE | PAGE_WRITECOMBINE);
    // Stock 64 MiB consoles may have fragmented memory: retain the original
    // single-slice behavior rather than refuse the entire title.
    if(!vertices_gpu&&vertex_capacity!=VERTICES_PER_DRAW){
        vertex_capacity=VERTICES_PER_DRAW;
        vertices_gpu=MmAllocateContiguousMemoryEx(sizeof *vertices_gpu*vertex_capacity,
            0,NV2A_ADDRESS_LIMIT,0,PAGE_READWRITE|PAGE_WRITECOMBINE);
    }
    if (!vertices_gpu) {
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
        pb_show_debug_screen();pb_hd_forget();howner.initialized=0;
#endif
        pb_kill();
        return false;
    }
#if defined(RS3D_NV2A_ARENA_DMA)
    // Do not fail the title if a backend cannot qualify the entire window.
    (void)xbox_VertexDmaOpen(&vertex_dma,vertices_gpu,sizeof *vertices_gpu*vertex_capacity,
                             NV2A_ADDRESS_LIMIT,physical);
#endif
    extra_count = extras;
#if defined(RS3D_NV2A_NATIVE_INDEX8)
    p8stats=(XboxIndex8Stats){0};
#endif
    initialized = true;
    pb_show_front_screen();
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    linit(extras);
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    pace_receipt=(XboxNvPaceReceipt){0};
    // A VBL landing during the startup register read is not a semantic
    // change to the SDK. Retry only this read-only initial qualification.
    pace_state=(XboxPaceState){0};
    for(unsigned attempt=0;attempt<3 && !pace_state.valid;++attempt)
        xbox_PaceInit(&pace_state,pb_back_buffer_width(),pb_back_buffer_height(),pb_back_buffer_pitch(),
                      pace_scan(),pace_back());
#endif
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    final_blit_ready=false;final_blit_eligible=false;final_receipt=(XboxNvBlitReceipt){0};
#if !defined(RS3D_NV2A_SERIAL) && !defined(RS3D_NV2A_ORIGINAL_DITHER)
    if(extras && pb_back_buffer_width()==XBOX_SHOW_W && pb_back_buffer_height()==XBOX_SHOW_H &&
       pb_back_buffer_pitch()==XBOX_SHOW_PITCH && pb_ColorFmt==XBOX_SHOW_FMT3D){
        // 16 PRAMIN bytes from the SDK's reserved block, once per pb_init.
        // Pinned SDK owns handles 2..14,16,17; it already binds GR 9f and 62
        // to subchannels 3 and 4. Class 30 explicitly disables optional state.
        struct s_CtxDma null_gr;
        pb_create_gr_ctx(XBOX_SHOW_NULL,GR_CLASS_30,&null_gr);
        if(null_gr.ChannelID==XBOX_SHOW_NULL && null_gr.Class==GR_CLASS_30 && null_gr.isGr==1 && null_gr.Inst){
            pb_bind_channel(&null_gr);final_blit_ready=true;
        }
    }
#endif
#endif
    upload_vertex_program();
    finish_gpu();
    return true;
}

bool xbox_NvInit(void) { return init(false); }
bool xbox_NvInitWithExtra(void) { return init(1); }
bool xbox_NvInitPictures(void) { return init(2); }

bool xbox_NvShutdown(void)
{
    if (!initialized || live_textures)
        return false;
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    if(frame_open||!hdrelease())return false;
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    xbox_NvLeaseBarrier(XBOX_LEASE_SHUTDOWN);
    // No next display enqueue: after the hardware+callback drain the SDK switches
    // scanout to its independent debug surface before freeing any framebuffer.
#endif
    finish_gpu();
#if defined(RS3D_NV2A_ARENA_DMA)
    vertex_dma=(XboxVertexDmaWindow){0};
#endif
    MmFreeContiguousMemory(vertices_gpu);
    vertices_gpu = NULL;
    vertex_capacity=vertex_used=0;
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    pace_state=(XboxPaceState){0};
#endif
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    final_blit_eligible=final_blit_ready=false;
#endif
#if !defined(RS3D_NV2A_NATIVE_HD720) || !RS3D_NV2A_NATIVE_HD720
    pb_show_debug_screen();
#endif
    pb_kill();
    initialized = frame_open = extra_valid[0] = extra_valid[1] = false;
    extra_count = 0; target = -1;
    presented = NULL;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    memset(&lease,0,sizeof lease);
#endif
    return true;
}

static bool begin(uint32_t clear_argb, int picture, bool clear)
{
    if (!initialized || frame_open || picture >= (int)extra_count ||
        (picture >= 0 && !clear && !extra_valid[picture]))
        return false;
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    if(picture<0||!hdclaim((unsigned)picture,clear))return false;
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
    const bool measure_show=picture<0 && xbox_RdetailShowActive();
    uint64_t show_start=measure_show?xbox_RdetailNow():0;
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    if(picture<0)pace_back_display(!clear);
#else
    if (picture < 0) pb_wait_for_vbl();
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    // Previous display copy still owns its slices until full FIFO+GR and actual
    // callback. pb_reset writes/reuses the DMA stream, so drain BEFORE that.
    xbox_NvLeaseBarrier(XBOX_LEASE_BEGIN);
    if(picture<0)lguard_display_destination();
#endif

#if defined(RS3D_NV2A_PRESENT_PHASES)
    uint64_t after_pace=measure_show?xbox_RdetailNow():0;
#endif
    pb_reset();
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    if(!pb_hd_target(hwrite.dst)){(void)xbox_HdEnd(&howner,&hwrite,false);hfailed=true;return false;}
    extra_valid[picture]=false;
#else
    if (picture >= 0) { pb_target_extra_buffer(picture); extra_valid[picture] = false; }
    else pb_target_back_buffer();
#endif
    // pbkit's target setup enables perspective/W depth (CONTROL0 bit16).
    // Our XYZRHW input already projects depth to screen Z, and W is only
    // the texture perspective denominator. Select the actual Z buffer
    // while retaining perspective-correct textures and stencil writes.
    // Xemu v0.8.141's pgraph/glsl/psh.c independently models these paths
    // as interpolation of vtxPos.z versus the W-based depth mode.
    uint32_t *control=pb_begin();
    control=pb_push1(control,NV097_SET_CONTROL0,
        NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE|
        NV097_SET_CONTROL0_TEXTURE_PERSPECTIVE_ENABLE|
        NV097_SET_CONTROL0_Z_FORMAT_FIXED);
    pb_end(control);
    target = picture;
    if (clear) {
        pb_erase_depth_stencil_buffer(0, 0, XBOX_RASTER_W, XBOX_RASTER_H);
        pb_fill(0, 0, XBOX_RASTER_W, XBOX_RASTER_H, clear_argb);
    }
#if defined(RS3D_NV2A_PRESENT_PHASES)
    uint64_t before_fence=measure_show?xbox_RdetailNow():0;
#endif
    finish_gpu();
#if defined(RS3D_NV2A_PRESENT_PHASES)
    if(measure_show)xbox_RdetailShowBegin(after_pace-show_start,before_fence-after_pace,xbox_RdetailNow()-before_fence);
#endif
#if defined(RS3D_NV2A_STATE_CACHE)
    // Target selection, pb_reset and any clear may alter GPU state.
    draw_state_valid=vertex_format_valid=false;
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_DETAIL_PROFILE)
    xbox_ScissorReset(&scissor_tracker,XBOX_SCISSOR_BEGIN);
#endif
#endif
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    // Only this completed, non-clearing display-target begin grants ownership.
    // An accepted ordinary draw revokes it even if a later readback drains its arena.
    final_blit_eligible=picture<0 && !clear;
#endif
    frame_open = true;
    return true;
}

bool xbox_NvBegin(uint32_t clear_argb) { return begin(clear_argb, -1, true); }
bool xbox_NvBeginDisplay(void) { return begin(0, -1, false); }
bool xbox_NvBeginExtra(uint32_t clear_argb) { return begin(clear_argb, 0, true); }

bool xbox_NvBeginPicture(unsigned picture, bool clear, uint32_t argb)
{
    return picture < extra_count && begin(argb, (int)picture, clear);
}

bool xbox_NvEndExtra(void)
{
    if (!initialized || !frame_open || target < 0) return false;
    finish_gpu();
    frame_open = false;
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    if(!xbox_HdEnd(&howner,&hwrite,true)){hfailed=true;return false;}
#endif
    extra_valid[target] = true; target = -1;
    return true;
}

static bool power_of_two(uint32_t n)
{
    return n && !(n & (n - 1));
}

// Rectangular power-of-two Morton layout: interleave bits while both axes
// exist, then append the remaining bits of the longer axis.
static uint32_t swizzled_index(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint32_t result = 0, dst = 1;
    for (uint32_t bit = 1; bit < w || bit < h; bit <<= 1) {
        if (bit < w) {
            if (x & bit) result |= dst;
            dst <<= 1;
        }
        if (bit < h) {
            if (y & bit) result |= dst;
            dst <<= 1;
        }
    }
    return result;
}

bool xbox_NvTextureUpdate(XboxNvTexture *t, uint32_t x, uint32_t y,
                          uint32_t width, uint32_t height, const uint8_t *rgba,
                          uint32_t source_pitch)
{
    if (!initialized || !t || !t->memory || !rgba || !width || !height ||
#if defined(RS3D_NV2A_NATIVE_INDEX8)
        t->indexed8 || // an RGBA store cannot address 1-byte index storage
#endif
        x >= t->width || y >= t->height || width > t->width - x ||
        height > t->height - y || source_pitch < width * 4 ||
        source_pitch > UINT32_MAX / height)
        XHG_FAIL(XHG_UPDATE|XHG_CONTRACT,width,height,UINT32_MAX,UINT32_MAX);
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    uint64_t wait_begin=xbox_RdetailNow();
#endif
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    // No previously queued sampling of a freshly allocated, never-submitted
    // surface is possible. Do not reset the live vertex arena on this path.
    const bool fresh = fresh_owner == t && t->memory == fresh_descriptor.memory &&
                       !x && !y && width == t->width && height == t->height &&
                       width == fresh_descriptor.width && height == fresh_descriptor.height &&
                       t->pitch == fresh_descriptor.pitch && t->swizzled == fresh_descriptor.swizzled;
    fresh_owner = NULL;
    if (!fresh)
#endif
    #if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_TEXTURE]);
#endif
    finish_gpu();
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    uint64_t write_begin=xbox_RdetailNow();
#endif
#if defined(RS3D_NV2A_MORTON_UPLOAD)
    // Linear textures and any unqualified descriptor retain their exact path.
    if(!t->swizzled || !xbox_MortonUpload(t->memory,t->width,t->height,x,y,width,height,rgba,source_pitch))
#endif
    for (uint32_t row = 0; row < height; ++row) {
        const uint8_t *src = rgba + row * source_pitch;
        for (uint32_t col = 0; col < width; ++col) {
            const uint8_t *c = src + col * 4;
            uint32_t argb = ((uint32_t)c[3] << 24) | ((uint32_t)c[0] << 16) |
                            ((uint32_t)c[1] << 8) | c[2];
            uint32_t index = t->swizzled ?
                swizzled_index(x + col, y + row, t->width, t->height) :
                ((y + row) * t->pitch / 4 + x + col);
            ((uint32_t*)t->memory)[index] = argb;
        }
    }
    __asm__ volatile("sfence" ::: "memory");
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    XHG_TEX(XHG_UPDATE|XHG_OK|XHG_NATIVE|(fresh?XHG_FRESH:0),width,height,width*height*4u,UINT32_MAX);
#else
    XHG_TEX(XHG_UPDATE|XHG_OK|XHG_NATIVE,width,height,width*height*4u,UINT32_MAX);
#endif
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    xbox_RdetailUpload(t->swizzled,width*height*4,write_begin-wait_begin,xbox_RdetailNow()-write_begin);
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    xbox_RdetailFreshUpload(fresh);
#endif
#endif
    return true;
}

bool xbox_NvTextureCreate(XboxNvTexture *t, uint32_t width, uint32_t height,
                          const uint8_t *rgba, uint32_t source_pitch)
{
    if (!initialized || !t || t->memory || !width || !height ||
        width > 1024 || height > 1024 ||
        (rgba && (source_pitch < width * 4 || source_pitch > UINT32_MAX / height)))
        XHG_FAIL(XHG_CREATE|XHG_CONTRACT,width,height,UINT32_MAX,UINT32_MAX);
    const bool swizzled = power_of_two(width) && power_of_two(height);
    const uint32_t pitch = swizzled ? width * 4 : (width * 4 + 63) & ~63u;
    void *memory = MmAllocateContiguousMemoryEx(pitch * height, 0,
        NV2A_ADDRESS_LIMIT, 0, PAGE_READWRITE | PAGE_WRITECOMBINE);
    if (!memory)
        XHG_FAIL(XHG_CREATE|XHG_ALLOC,width,height,pitch*height,0);
    *t = (XboxNvTexture){memory, width, height, pitch, swizzled};
    XHG_TEX(XHG_CREATE|XHG_OK|XHG_NATIVE,width,height,pitch*height,(uint32_t)MmQueryAllocationSize(memory));
    // Same newly allocated byte extent, including linear row padding.
    // Keep the clear before residency/accounting, upload and the final fence.
#if defined(XBOX_NATIVE_TEXTURE_CLEAR_WORDS)
    if(!xbox_TryZeroTextureWords(memory,(size_t)pitch*height))
#endif
        memset(memory, 0, pitch * height);
    ++live_textures;
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    // Only this allocator can mint the witness. Borrowed surfaces cannot.
    fresh_owner = t;
    fresh_descriptor = *t;
#endif
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    xbox_RdetailResidency(1,pitch*height);
#endif
    if (rgba && !xbox_NvTextureUpdate(t, 0, 0, width, height, rgba, source_pitch)) {
        xbox_NvTextureDestroy(t);
        return false;
    }
    __asm__ volatile("sfence" ::: "memory");
    return true;
}

#if defined(RS3D_NV2A_NATIVE_INDEX8)
// One owned contiguous range: Morton indices followed by a 64-byte-aligned
// 256-entry A8R8G8B8 table. Neither CPU index/palette pointer is retained.
bool xbox_NvIndex8Create(XboxNvTexture *t,uint32_t w,uint32_t h,uint32_t n,uint32_t entries)
{
    XboxIndex8Plan p;
    if(!initialized||!t||t->memory||!xbox_Index8Plan(w,h,n,entries,&p))XHG_FAIL(XHG_CREATE|XHG_P8|XHG_CONTRACT,w,h,UINT32_MAX,UINT32_MAX);
    void *m=MmAllocateContiguousMemoryEx(p.total,0,NV2A_ADDRESS_LIMIT,0,PAGE_READWRITE|PAGE_WRITECOMBINE);
    if(!m)XHG_FAIL(XHG_CREATE|XHG_P8|XHG_ALLOC,w,h,p.total,0);
    if((uintptr_t)m&63u){MmFreeContiguousMemory(m);XHG_FAIL(XHG_CREATE|XHG_P8|XHG_ALIGNMENT,w,h,p.total,UINT32_MAX);}
    *t=(XboxNvTexture){.memory=m,.width=w,.height=h,.pitch=w,.swizzled=true,.indexed8=true};
    XHG_TEX(XHG_CREATE|XHG_P8|XHG_OK|XHG_NATIVE,w,h,p.total,(uint32_t)MmQueryAllocationSize(m));
    memset(m,0,p.total);__asm__ volatile("sfence":::"memory");
    ++live_textures;++p8stats.live;p8inc(&p8stats.created);
    p8stats.original_pages+=p.base_pages;p8stats.index_pages+=p.p8_pages;
    uint32_t saved=p8stats.original_pages-p8stats.index_pages;
    if(saved>p8stats.peak_saved_pages)p8stats.peak_saved_pages=saved;
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    xbox_RdetailResidency(1,p.total);
#endif
    return true;
}
bool xbox_NvIndex8Update(XboxNvTexture *t,const uint8_t *idx,uint32_t n,const uint8_t *pal,uint32_t entries)
{
    XboxIndex8Plan p;
    if(!initialized||!t||!t->indexed8||!t->swizzled||t->pitch!=t->width||
       !xbox_Index8Plan(t->width,t->height,n,entries,&p)||
       !xbox_Index8Source(t->memory,p.total,idx,n,pal,entries,t->width,t->height,&p))XHG_FAIL(XHG_UPDATE|XHG_P8|XHG_CONTRACT,0,0,n,UINT32_MAX);
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    uint64_t t0=xbox_RdetailNow();
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_TEXTURE]);
#endif
    // The original upload waits on both FIFO and raster completion, even for a
    // first fill. Do not retain deferred/fresh credit on this new path.
    finish_gpu();
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    uint64_t t1=xbox_RdetailNow();
#endif
    xbox_Index8Store(t->memory,&p,t->width,t->height,idx,pal,entries);
    __asm__ volatile("sfence":::"memory");p8inc(&p8stats.uploads);
#if defined(XBOX_FRESH_INDEX8_ACTIVE)
    XHG_TEX(XHG_UPDATE|XHG_P8|XHG_OK|XHG_NATIVE|(first?XHG_FRESH:0),t->width,t->height,p.index+1024u,UINT32_MAX);
#else
    XHG_TEX(XHG_UPDATE|XHG_P8|XHG_OK|XHG_NATIVE,t->width,t->height,p.index+1024u,UINT32_MAX);
#endif
#if defined(RS3D_NV2A_DETAIL_PROFILE)
    xbox_RdetailUpload(1,p.index+1024u,t1-t0,xbox_RdetailNow()-t1);
#endif
    return true;
}
#endif

void xbox_NvTextureDestroy(XboxNvTexture *t)
{
    if (!initialized || !t || !t->memory)
        return;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_TEXTURE]);
#endif
    finish_gpu();
    MmFreeContiguousMemory(t->memory);
#if defined(XHG_ACTIVE)
    // Descriptor is still our own struct, **not** the now-freed underlying allocation.
    bool xhg_p8=false;
#if defined(RS3D_NV2A_NATIVE_INDEX8)
    xhg_p8=t->indexed8;
#endif
    XHG_TEX(XHG_FREE|XHG_OK|XHG_NATIVE|(xhg_p8?XHG_P8:0),t->width,t->height,
            xhg_p8?((t->width*t->height+63u)&~63u)+1024u:t->pitch*t->height,UINT32_MAX);
#endif
#if defined(RS3D_NV2A_NATIVE_INDEX8)
    if(t->indexed8){XboxIndex8Plan p;
        // This private descriptor can only have been minted by the allocator above.
        if(xbox_Index8Plan(t->width,t->height,t->width*t->height,256,&p)){
            --p8stats.live;p8inc(&p8stats.freed);p8stats.original_pages-=p.base_pages;p8stats.index_pages-=p.p8_pages;
#if defined(RS3D_NV2A_DETAIL_PROFILE)
            xbox_RdetailResidency(0,p.total);
#endif
        }
    }else
#endif
    {
#if defined(RS3D_NV2A_DETAIL_PROFILE)
        xbox_RdetailResidency(0,t->pitch*t->height);
#endif
    }
    memset(t, 0, sizeof *t);
    --live_textures;
}

static uint32_t log2pow2(uint32_t n)
{
#if defined(RS3D_NV2A_TEXTURE_DIM_BSR)
    // floor(log2(n)), with zero returning zero just like the shift loop.
    // OR 1 preserves every nonzero input's top bit and makes CLZ defined.
    _Static_assert(sizeof(unsigned)*__CHAR_BIT__==32,"32-bit NXDK unsigned");
    return 31u-(uint32_t)__builtin_clz((unsigned)n|1u);
#else
    uint32_t r = 0;
    while (n > 1) { n >>= 1; ++r; }
    return r;
#endif
}

// Keep this specialization local to texture binding. Other push-buffer paths
// and all original begin/end boundaries continue to use the SDK unchanged.
#if defined(RS3D_NV2A_TEXTURE_PUSH_DIRECT)
#include "xbox/texture_method_writer.h"
#define XBOX_TEXTURE_PACKET_PUSH1 xbox_TextureMethodWrite1
#else
#define XBOX_TEXTURE_PACKET_PUSH1 pb_push1
#endif
static uint32_t *texture_packet(uint32_t *p,const XboxNvTexture *t, const XboxNvState *s)
{
    if (t) {
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_OFFSET, physical(t->memory));
        if (t->swizzled) {
            uint32_t format = 0x0001062a | (log2pow2(t->width) << 20) |
                              (log2pow2(t->height) << 24);
#if defined(RS3D_NV2A_NATIVE_INDEX8)
            if(t->indexed8){
                uint32_t po=(t->width*t->height+63u)&~63u;
                // Original pbkit binds both texture DMA contexts to the same
                // physical aperture. Select B just as the existing texture fmt.
                uint32_t pb=physical((uint8_t*)t->memory+po);
                p=XBOX_TEXTURE_PACKET_PUSH1(p,NV097_SET_TEXTURE_PALETTE,
                    (pb&NV097_SET_TEXTURE_PALETTE_OFFSET)|NV097_SET_TEXTURE_PALETTE_CONTEXT_DMA);
                format=(format&~NV097_SET_TEXTURE_FORMAT_COLOR)|
                    (NV097_SET_TEXTURE_FORMAT_COLOR_SZ_I8_A8R8G8B8<<8);
            }
#endif
            p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_FORMAT, format);
        } else {
            // Native DMA 2, 2D, border color, one-level linear ARGB texture.
            p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_FORMAT, 0x0001122a);
            p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_CONTROL1, t->pitch << 16);
            p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_IMAGE_RECT, (t->width << 16) | t->height);
        }
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_ADDRESS,
            0x00030000 | ((s->clamp_v ? 3u : 1u) << 8) | (s->clamp_u ? 3u : 1u));
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_CONTROL0, 0x4003ffc0);
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_FILTER, s->linear_filter ? 0x02022000 : 0x01012000);
    } else {
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_CONTROL0, 0x0003ffc0);
    }
    for (unsigned i = 1; i < 4; ++i)
        p = XBOX_TEXTURE_PACKET_PUSH1(p, NV097_SET_TEXTURE_CONTROL0 + i * 0x40, 0x0003ffc0);
    return p;
}
#undef XBOX_TEXTURE_PACKET_PUSH1
#if !defined(RS3D_NV2A_DRAW_COMMIT) || !defined(RS3D_NV2A_PACKET_BATCH)
static void set_texture(const XboxNvTexture *t,const XboxNvState *s)
{
    uint32_t *p=pb_begin();
    pb_end(texture_packet(p,t,s));
}
#endif

static void set_state(const XboxNvState *s)
{
    uint32_t *p = pb_begin();
#if defined(NXDK) && defined(RS3D_NV2A_ORIGINAL_DITHER)
    p=pb_push1(p,NV097_SET_DITHER_ENABLE,s->original_dither?1u:0u);
#endif
    p = pb_push1(p, NV097_SET_CULL_FACE_ENABLE, s->cull != XBOX_NV_CULL_OFF);
    p = pb_push1(p, NV097_SET_FRONT_FACE, NV097_SET_FRONT_FACE_V_CCW);
    p = pb_push1(p, NV097_SET_CULL_FACE,
        s->cull == XBOX_NV_CULL_CW ? NV097_SET_CULL_FACE_V_BACK : NV097_SET_CULL_FACE_V_FRONT);
    p = pb_push1(p, NV097_SET_ALPHA_TEST_ENABLE, s->alpha_test);
    if (s->alpha_test) {
        p = pb_push1(p, NV097_SET_ALPHA_FUNC, NV097_SET_ALPHA_FUNC_V_GREATER);
        p = pb_push1(p, NV097_SET_ALPHA_REF, 0);
    }
    p = pb_push1(p, NV097_SET_DEPTH_TEST_ENABLE, s->depth != XBOX_NV_DEPTH_OFF || s->depth_write);
    p = pb_push1(p, NV097_SET_DEPTH_FUNC,
        s->depth == XBOX_NV_DEPTH_LESS ? NV097_SET_DEPTH_FUNC_V_LESS :
        s->depth == XBOX_NV_DEPTH_LEQUAL ? NV097_SET_DEPTH_FUNC_V_LEQUAL :
        NV097_SET_DEPTH_FUNC_V_ALWAYS);
    p = pb_push1(p, NV097_SET_DEPTH_MASK, s->depth_write);
    uint32_t mask = 0;
    if (s->rgba_write_mask & 1) mask |= NV097_SET_COLOR_MASK_RED_WRITE_ENABLE;
    if (s->rgba_write_mask & 2) mask |= NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE;
    if (s->rgba_write_mask & 4) mask |= NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE;
    if (s->rgba_write_mask & 8) mask |= NV097_SET_COLOR_MASK_ALPHA_WRITE_ENABLE;
    p = pb_push1(p, NV097_SET_COLOR_MASK, mask);
    p = pb_push1(p, NV097_SET_BLEND_ENABLE, s->blend != XBOX_NV_BLEND_OFF);
    if (s->blend != XBOX_NV_BLEND_OFF) {
        p = pb_push1(p, NV097_SET_BLEND_EQUATION, NV097_SET_BLEND_EQUATION_V_FUNC_ADD);
        p = pb_push1(p, NV097_SET_BLEND_FUNC_SFACTOR, s->blend == XBOX_NV_BLEND_ADD ?
            NV097_SET_BLEND_FUNC_SFACTOR_V_ONE : NV097_SET_BLEND_FUNC_SFACTOR_V_SRC_ALPHA);
        p = pb_push1(p, NV097_SET_BLEND_FUNC_DFACTOR, s->blend == XBOX_NV_BLEND_ADD ?
            NV097_SET_BLEND_FUNC_DFACTOR_V_ONE : NV097_SET_BLEND_FUNC_DFACTOR_V_ONE_MINUS_SRC_ALPHA);
    }
#if defined(RS3D_NV2A_REUSE_RASTER_SCISSOR) && defined(RS3D_NV2A_STATE_CACHE)
    // The only live raster owner is this target's command stream. Never suppress
    // initialization: every begin and accepted alternate blit clear draw_state_valid.
    // Keep all other raster writes (including conditional ones); preserve their pb_end.
    _Static_assert(sizeof s->scissor==8,"four native 16-bit window coordinates");
    if(draw_state_valid && xbox_DrawKeyEqual(s->scissor,previous_state.scissor,sizeof s->scissor)){
        pb_end(p);
        return;
    }
#endif
    p = pb_push1(p, NV097_SET_WINDOW_CLIP_TYPE, 0);
    const uint32_t x = s->scissor[0], y = s->scissor[1];
    const uint32_t right = x + s->scissor[2] - 1, bottom = y + s->scissor[3] - 1;
    for (unsigned i = 0; i < 8; ++i) {
        p = pb_push1(p, NV097_SET_WINDOW_CLIP_HORIZONTAL + 4*i, (right << 16) | x);
        p = pb_push1(p, NV097_SET_WINDOW_CLIP_VERTICAL + 4*i, (bottom << 16) | y);
    }
    pb_end(p);
}

static uint32_t *attribute_packet(uint32_t *p,unsigned index,unsigned size,unsigned format,const void *data)
{
#if defined(RS3D_NV2A_STATE_CACHE)
    if(!vertex_format_valid)
#endif
        p = pb_push1(p, NV097_SET_VERTEX_DATA_ARRAY_FORMAT + index * 4,
            format | (size << 4) | (sizeof(NativeVertex) << 8));
    uint32_t address;
#if defined(RS3D_NV2A_ARENA_DMA)
    if(!xbox_VertexDmaAddress(&vertex_dma,data,&address))
#endif
        address=physical(data);
    return pb_push1(p, NV097_SET_VERTEX_DATA_ARRAY_OFFSET + index * 4, address);
}
#if defined(XBOX_VERTEX_OFFSET_PACKET)
// Only the known format within this target may take the short CPU path.
// Do not cache or omit offsets: all four original NV097 methods still go
// through pbkit in their original order and begin/end block. Any refusal is
// handled by attribute_packet, including its separate per-field fallbacks.
static inline bool emit_known_vertex_offsets(uint32_t **packet,const NativeVertex *v)
{
    uint32_t bus;
    if(!vertex_format_valid || !xbox_VertexDmaSpan(&vertex_dma,v,sizeof *v,&bus))return false;
    uint32_t *p=*packet;
    p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET+0*4,bus+offsetof(NativeVertex,position));
    p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET+3*4,bus+offsetof(NativeVertex,color));
    p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET+4*4,bus+offsetof(NativeVertex,fog));
    p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET+9*4,bus+offsetof(NativeVertex,tex));
    *packet=p;
    return true;
}
#endif
#if !defined(RS3D_NV2A_PACKET_BATCH)
static void attribute(unsigned index,unsigned size,unsigned format,const void *data)
{
    pb_end(attribute_packet(pb_begin(),index,size,format,data));
}
#endif

#if defined(XBOX_ISSUED_CLIP)
static bool draw_tl(const D3DTLVERTEX *v,uint32_t count,
                    const XboxNvState *s,const XboxNvTexture *t,bool issued)
#else
bool xbox_NvDrawTL(const D3DTLVERTEX *v, uint32_t count,
                   const XboxNvState *s, const XboxNvTexture *t)
#endif
{
    if (!initialized || !frame_open || !v || !s || !count || count % 3 ||
        count > VERTICES_PER_DRAW || (unsigned)s->color > XBOX_NV_MODULATE ||
        (unsigned)s->alpha > XBOX_NV_MODULATE || (unsigned)s->cull > XBOX_NV_CULL_CCW ||
        (unsigned)s->depth > XBOX_NV_DEPTH_LEQUAL || (unsigned)s->blend > XBOX_NV_BLEND_ADD ||
        (s->rgba_write_mask & ~15u) || !s->scissor[2] || !s->scissor[3] ||
        s->scissor[0] + s->scissor[2] > XBOX_RASTER_W || s->scissor[1] + s->scissor[3] > XBOX_RASTER_H ||
        ((s->color != XBOX_NV_VERTEX || s->alpha != XBOX_NV_VERTEX) &&
         (!t || !t->memory || (!t->swizzled && (!s->clamp_u || !s->clamp_v)))))
        return false;
    // Validate all input before touching the GPU. No silent proxy for a
    // clipped/non-finite original vertex.
#if defined(XBOX_ISSUED_CLIP)
    if (!(issued ? issued_clip_valid(v,count) : strict_clip_valid(v,count)))
        return false;
#else
    for (uint32_t i = 0; i < count; ++i)
        if (!xbox_Finite32(v[i].sx) || !xbox_Finite32(v[i].sy) || !xbox_Finite32(v[i].sz) ||
            !xbox_Finite32(v[i].rhw) || v[i].rhw <= 0 || v[i].sz < 0 || v[i].sz > 1 ||
            !xbox_Finite32(v[i].tu) || !xbox_Finite32(v[i].tv))
            return false;
#endif
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    // Invalidate before issuing any GPU work, including draws via shallow
    // copies or descriptors aliasing an allocation at a different address.
    fresh_owner = NULL;
#endif
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    final_blit_eligible=false;
#endif
    // The previous implementation overwrote one static slice after a full
    // GPU stall before every draw. Reserve disjoint slices until the next
    // actual fence, keeping FIFO state and texture ordering unchanged.
#ifdef RS3D_NV2A_SERIAL
    XSP_NATIVE(XSP_FENCE);
    finish_gpu();
    XSP_NATIVE(XSP_CHECK);
#endif
    if(count>vertex_capacity-vertex_used){
        XSP_NATIVE(XSP_FENCE);
#if defined(XHG_ACTIVE)
        const uint64_t xhg_old=xhg.gpu_wait_ticks;
#endif
        finish_gpu();
#if defined(XHG_ACTIVE)
        ++xhg.arena_stalls;
        if(xhg_old==UINT64_MAX||xhg.gpu_wait_ticks==UINT64_MAX)xhg.arena_wait_ticks=UINT64_MAX;
        else xhg_delta(&xhg.arena_wait_ticks,xhg_old,xhg.gpu_wait_ticks);
#endif
        XSP_NATIVE(XSP_CHECK);
    }
    XSP_NATIVE(XSP_PACK);
    NativeVertex *upload=vertices_gpu+vertex_used;
    vertex_used+=count;
    XHG_DO(if(xhg.arena_used_hi<vertex_used)xhg.arena_used_hi=vertex_used);
    for (uint32_t i = 0; i < count; ++i) {
        NativeVertex *o = &upload[i];
        o->position[0] = v[i].sx;
        o->position[1] = v[i].sy;
        o->position[2] = v[i].sz * 16777215.0f;
        o->position[3] = 1.0f / v[i].rhw;
        const uint32_t c = v[i].color;
#if defined(RS3D_NV2A_PACKED_VERTEX)
        // NV2A's normalized UB_D3D attribute swizzles packed BGRA bytes
        // to the same shader RGBA contract. Retain original color bits.
        o->color=c;
#else
        o->color[0] = ((c >> 16) & 255) / 255.0f;
        o->color[1] = ((c >> 8) & 255) / 255.0f;
        o->color[2] = (c & 255) / 255.0f;
        o->color[3] = (c >> 24) / 255.0f;
#endif
        o->tex[0] = t ? v[i].tu * (t->swizzled ? 1 : t->width) : 0;
        o->tex[1] = t ? v[i].tv * (t->swizzled ? 1 : t->height) : 0;
#if !defined(RS3D_NV2A_PACKED_VERTEX) || !defined(RS3D_NV2A_COMPACT_NATIVE_UV)
        o->tex[2] = 0; o->tex[3] = 1;
#endif
#if defined(RS3D_NV2A_PACKED_VERTEX)
        o->fog=(v[i].specular>>24)*0x01010101u;
#else
        o->fog[0] = o->fog[1] = o->fog[2] = o->fog[3] = (v[i].specular >> 24) / 255.0f;
#endif
    }
    __asm__ volatile("sfence" ::: "memory");
    XSP_NATIVE(XSP_DRIVER);
#if defined(RS3D_NV2A_STATE_CACHE)
    if(!draw_state_valid || !same_pixel_program(s,&previous_state))
        pixel_program(s->color, s->alpha, s->fog, s->fog_argb);
    if(!draw_state_valid || !same_raster_state(s,&previous_state)){
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_DETAIL_PROFILE)
        // Observe the original full-setter decision, independently of any
        // optional reuse inside that setter. No classification changes it.
        xbox_ScissorSet(&scissor_tracker,draw_state_valid,s->scissor,previous_state.scissor);
#endif
        set_state(s);
    }
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_DETAIL_PROFILE)
    else xbox_ScissorHit(&scissor_tracker);
#endif
    previous_state=*s;
    draw_state_valid=true;
#else
    pixel_program(s->color, s->alpha, s->fog, s->fog_argb);
    set_state(s);
#endif
    const XboxNvTexture *binding=s->color == XBOX_NV_VERTEX && s->alpha == XBOX_NV_VERTEX ? NULL : t;
    uint32_t *p;
#if defined(RS3D_NV2A_DRAW_COMMIT) && defined(RS3D_NV2A_PACKET_BATCH)
    // pbkit's debug contract limits each begin/end block to 128 dwords.
    // Keep the exact texture/attribute methods, in the original order.
    // The largest prefix is 22 texture + 17 default format + 16 attribute
    // dwords. Each draw segment is exactly six dwords. A larger draw gets
    // its own block (at most 17 segments, 102 dwords).
    uint32_t *packet=pb_begin();
    p=texture_packet(packet,binding,s);
#else
    set_texture(binding,s);
#endif
#if defined(RS3D_NV2A_STATE_CACHE)
    if(!vertex_format_valid)
#endif
    {
#if !defined(RS3D_NV2A_DRAW_COMMIT) || !defined(RS3D_NV2A_PACKET_BATCH)
        p=pb_begin();
#endif
        pb_push(p++, NV097_SET_VERTEX_DATA_ARRAY_FORMAT, 16);
        for (unsigned i = 0; i < 16; ++i)
            *p++ = NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F;
#if !defined(RS3D_NV2A_DRAW_COMMIT) || !defined(RS3D_NV2A_PACKET_BATCH)
        pb_end(p);
#endif
    }
#if defined(RS3D_NV2A_PACKET_BATCH)
    // Identical methods in identical order. Only the CPU push-buffer
    // commit boundary changes; all four offsets remain per-draw.
#if !defined(RS3D_NV2A_DRAW_COMMIT)
    p=pb_begin();
#endif
#if defined(XBOX_VERTEX_OFFSET_PACKET)
    if(!emit_known_vertex_offsets(&p,upload)){
#endif
    p=attribute_packet(p,0,4,NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F,&upload[0].position);
    p=attribute_packet(p,3,4,NV_COLOR_FORMAT,&upload[0].color);
    p=attribute_packet(p,4,4,NV_COLOR_FORMAT,&upload[0].fog);
    p=attribute_packet(p,9,NV_TEX_SIZE,NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F,&upload[0].tex);
#if defined(XBOX_VERTEX_OFFSET_PACKET)
    }
#endif
#if !defined(RS3D_NV2A_DRAW_COMMIT)
    pb_end(p);
#endif
#else
    attribute(0,4,NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F,&upload[0].position);
    attribute(3,4,NV_COLOR_FORMAT,&upload[0].color);
    attribute(4,4,NV_COLOR_FORMAT,&upload[0].fog);
    attribute(9,NV_TEX_SIZE,NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F,&upload[0].tex);
#endif
#if defined(RS3D_NV2A_STATE_CACHE)
    vertex_format_valid=true;
#endif

    // Hardware draw-array packets encode at most 256 vertices. Keep each
    // packet a whole number of triangles within the begin/end primitive.
#if defined(RS3D_NV2A_PACKET_BATCH)
#if defined(RS3D_NV2A_DRAW_COMMIT)
    if ((uint32_t)(p-packet) + 6*((count+254)/255) > 128) {
        pb_end(p);
        p=pb_begin();
    }
#else
    p=pb_begin();
#endif
#endif
    for (uint32_t first = 0; first < count;) {
        uint32_t n = count - first;
        if (n > 255)
            n = 255;
#if !defined(RS3D_NV2A_PACKET_BATCH)
        p = pb_begin();
#endif
        p = pb_push1(p, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_TRIANGLES);
        p = pb_push1(p, 0x40000000 | NV097_DRAW_ARRAYS, ((n - 1) << 24) | first);
        p = pb_push1(p, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_END);
#if !defined(RS3D_NV2A_PACKET_BATCH)
        pb_end(p);
#endif
        first += n;
    }
#if defined(RS3D_NV2A_PACKET_BATCH)
    pb_end(p);
#endif
    return true;
}

#if defined(XBOX_ISSUED_CLIP)
bool xbox_NvDrawTL(const D3DTLVERTEX *v,uint32_t n,const XboxNvState *s,const XboxNvTexture *t)
{
    // Public and non-clip producers retain the complete ordered checks.
    return draw_tl(v,n,s,t,false);
}

bool xbox_NvDrawIssuedClip(const XboxNvState *s,const XboxNvTexture *t)
{
    // No caller-supplied vertex address, count, or "already validated" flag.
    // Consume before any draw/header check; a failed draw cannot leave credit.
    uint32_t n;
    const D3DTLVERTEX *v=xbox_ModernTakeIssuedClip(&n);
    return v && draw_tl(v,n,s,t,true);
}
#endif

const uint32_t *xbox_NvReadBack(uint32_t *pitch)
{
    if (!initialized || !frame_open || !pitch)
        return NULL;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_READ]);
#endif
    finish_gpu();
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    final_blit_eligible=false; // an unqualified inspection does not reopen a display begin
#endif
    *pitch = pb_back_buffer_pitch();
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    return howner.writing&&target==(int)hwrite.logical?pb_hd_slot_cpu(hwrite.dst):NULL;
#else
    return (const uint32_t*)(const void*)(target >= 0 ? pb_extra_buffer(target) : pb_back_buffer());
#endif
}

const uint32_t *xbox_NvReadPicture(unsigned picture, uint32_t *pitch)
{
    if (!initialized || picture >= extra_count || !extra_valid[picture] || !pitch || frame_open) return NULL;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_READ]);
#endif
    finish_gpu();
    *pitch = pb_back_buffer_pitch();
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    pb_present_ring_receipt r;if(!hdwait(&r)||!howner.valid[picture])return NULL;
    return pb_hd_slot_cpu(howner.pic[picture]);
#else
    return (const uint32_t*)(const void*)pb_extra_buffer(picture);
#endif
}

const uint32_t *xbox_NvReadExtra(uint32_t *pitch) { return xbox_NvReadPicture(0, pitch); }

const uint32_t *xbox_NvReadPresented(uint32_t *pitch)
{
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
    pb_present_ring_receipt r;
    if(!initialized||!pitch||frame_open||!hdwait(&r)||!hstats.retired)return NULL;
    finish_gpu();*pitch=hlayout.color_pitch;return pb_hd_slot_cpu(howner.scan);
#else
    if (!initialized || !presented || !pitch || frame_open) return NULL;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.cpu)li(&lease.stats.reasons[XBOX_LEASE_READ]);
#endif
    finish_gpu();
    *pitch = pb_back_buffer_pitch();
    return presented;
#endif
}

bool xbox_NvCopyPictureToBack(unsigned picture)
{
    if (!initialized || !frame_open || target >= 0 || picture >= extra_count || !extra_valid[picture]) return false;
    // The GPU-owned extra surface is borrowed, never freed as a texture.
    XboxNvTexture t = {pb_extra_buffer(picture), 640, 480, pb_back_buffer_pitch(), false};
    XboxNvState s = {.color=XBOX_NV_TEXTURE, .alpha=XBOX_NV_TEXTURE,
        .rgba_write_mask=15, .clamp_u=true, .clamp_v=true, .scissor={0,0,640,480}};
    const D3DTLVERTEX v[] = {
        {0,0,0,1,0xffffffff,0,0,0}, {640,0,0,1,0xffffffff,0,1,0},
        {0,480,0,1,0xffffffff,0,0,1}, {640,0,0,1,0xffffffff,0,1,0},
        {640,480,0,1,0xffffffff,0,1,1}, {0,480,0,1,0xffffffff,0,0,1}
    };
    return xbox_NvDrawTL(v,6,&s,&t);
}

#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
bool xbox_NvCopyForFinalShow(unsigned picture)
{
    // Preserve the old rejection contract. Never manufacture a picture or a successful show.
    if(!initialized || !frame_open || target>=0 || picture>=extra_count || !extra_valid[picture])
        return false;
    if(final_blit_ready && final_blit_eligible && !vertex_used && vertex_capacity>=6){
        const void *src=pb_extra_buffer(picture),*dst=pb_back_buffer();
        if(src && dst && src!=dst){
            const uint32_t src_bus=physical(src),dst_bus=physical(dst);
            if(xbox_FinalBlitQualified(pb_back_buffer_width(),pb_back_buffer_height(),pb_back_buffer_pitch(),
                                       pb_ColorFmt,src_bus,dst_bus)){
                // Both live pbkit allocations are physically contiguous. The preceding display
                // begin has fenced DMA11's retarget to this very back; do not add dst_bus twice.
                // Source is read-only. Do not advance the ring, reset the arena or move a fence.
                pb_end(xbox_FinalBlitPacket(pb_begin(),src_bus));
                final_blit_eligible=false;final_count(&final_receipt.copies);
#if defined(RS3D_NV2A_PRESENT_PHASES)
                xbox_RdetailShowBlit(1);
#endif
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
                fresh_owner=NULL;
#endif
#if defined(RS3D_NV2A_STATE_CACHE)
                draw_state_valid=vertex_format_valid=false;
#if defined(RS3D_NV2A_SCISSOR_DEMAND) && defined(RS3D_NV2A_DETAIL_PROFILE)
                xbox_ScissorReset(&scissor_tracker,XBOX_SCISSOR_BLIT);
#endif
#endif
                return true;
            }
        }
    }
    bool copied=xbox_NvCopyPictureToBack(picture);
    if(copied){
        final_count(&final_receipt.fallbacks);
#if defined(RS3D_NV2A_PRESENT_PHASES)
        xbox_RdetailShowBlit(0);
#endif
    }
    return copied;
}
#endif

bool xbox_NvCopyExtraToBack(void) { return xbox_NvCopyPictureToBack(0); }

#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
static bool present_owned(bool authored,const void *source)
#else
bool xbox_NvPresent(void)
#endif
{
    if (!initialized || !frame_open || target >= 0)
        return false;
#if defined(RS3D_NV2A_PRESENT_PHASES)
    const bool measure_show=xbox_RdetailShowActive();
    uint64_t start=measure_show?xbox_RdetailNow():0;
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    XboxLeaseRing observed={0};
    if(authored)li(&lease.stats.attempts);
    bool fast=lqualify(authored,&observed);
    if(fast){
        const void *dst=pb_back_buffer();
        fast=source&&dst&&xbox_LeaseSource(&observed,physical(source),physical(dst));
    }
    bool sampled=fast;
    if(!fast){
        finish_gpu();
        sampled=lease.track && lsample(&observed);
        if(authored)li(&lease.stats.sync);
    }
#else
    finish_gpu();
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
    uint64_t queue_start=measure_show?xbox_RdetailNow():0;
    uint32_t retries=0;
#endif
    presented = (const uint32_t*)(const void*)pb_back_buffer();
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    XboxPaceScan before={0};
    uint32_t submitted=0;
    if(pace_state.valid){submitted=presented?physical(presented):0;before=pace_scan();}
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(lease.handoff_check)lcheck_stock_enqueue();
#endif
    while (pb_finished()) {
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
        // Never mint a generation for a failed enqueue. A surprise full queue
        // invalidates fast ownership; preserve old wait, arena fence and retry.
        if(fast){finish_gpu();fast=false;li(&lease.stats.sync);}
        sampled=lease.track && lsample(&observed);
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
        if(measure_show && retries!=UINT32_MAX)++retries;
#endif
    }
#if defined(RS3D_NV2A_PRESENT_PHASES)
    if(measure_show)xbox_RdetailShowEnd(queue_start-start,xbox_RdetailNow()-queue_start,retries);
#endif
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    pace_inc(&pace_receipt.queued);
    if(pace_state.valid)xbox_PaceSubmitted(&pace_state,submitted,before,pace_scan());
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    llatch(fast,&observed,sampled);
#endif
    frame_open = false;
    return true;
}
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
bool xbox_NvPresent(void){return present_owned(false,NULL);}
bool xbox_NvShowOwnedFinal(unsigned picture)
{
    // Compound call: no opportunity for a stale grant, arbitrary extra draw,
    // previous borrowed buffer, or interposed read before this exact quad.
    if(!xbox_NvBeginDisplay())return false;
#if defined(RS3D_NV2A_PRESENT_PHASES)
    bool m=xbox_RdetailShowActive();uint64_t t=m?xbox_RdetailNow():0;
#endif
    if(!xbox_NvCopyPictureToBack(picture))return false;
#if defined(RS3D_NV2A_PRESENT_PHASES)
    if(m)xbox_RdetailShowCopy(xbox_RdetailNow()-t);
#endif
    return present_owned(true,pb_extra_buffer(picture));
}
#endif
#endif
