// Original Modern HAL front/back contract implemented using native NV2A.
// All calls are serialized by the existing HAL render/framebuffer semaphores.
#if defined(NXDK) && defined(RE_MODERN_RENDERER) && !defined(RE_ENHANCEMENTS)
#include <windows.h>
#include <hal/video.h>
#include <hal/debug.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "xbox/modern_submit.h"
#if defined(RS3D_XBOX_HW_PROFILE) && RS3D_XBOX_HW_PROFILE
#include "xbox/hw_profile.h"
#define XBOX_HW_SUBMIT 1
#endif
#include "xbox/submit_phase_profile.h"

#if defined(NXDK) && defined(RS3D_NV2A_DETAIL_PROFILE)
#include "xbox/render_detail.h"
#endif
#include "xbox/bgfx_texture.h"
#if defined(RS3D_NV2A_NATIVE_HD720) && RS3D_NV2A_NATIVE_HD720
#include "xbox/hd720_device.h"
#include "xbox/hd720_shell.h"
#include "xbox/raster_size.h"
#define XHD_DEVICE 1
#if defined(RS3D_NV2A_HD_LAZY_FULL_SHELL) && RS3D_NV2A_HD_LAZY_FULL_SHELL
#define XHD_LAZY_FULL 1
#endif
static unsigned hd_pending_domain,hd_committed_domain;
void xbox_HdSetDomain(bool mission){__atomic_store_n(&hd_pending_domain,(unsigned)mission,__ATOMIC_RELEASE);}
bool xbox_HdIsMission(void){return __atomic_load_n(&hd_committed_domain,__ATOMIC_ACQUIRE)!=0;}
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
#include "xbox/present_lease_api.h"
#endif


enum { W=640,H=480,N=W*H };
static struct { s16 width,height,top,bottom; u32 bpp; } mode;
static unsigned front;
static bool up,locked,locked_back,front_stale;
static uint8_t *soft,*back_copy;
#if !defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
static uint8_t *rgba;
#endif
static XboxNvTexture shell;
#if defined(RS3D_NV2A_PROFILE)
// Test-only timing of real work. No change to simulation time or rendering.
static struct {
    uint32_t frames,submits,draws,packets,input,output,clipped;
    uint32_t begin_ms,submit_ms,end_ms,flip_ms,window_start;
} profile;
#endif
u32 hmap_Init(void);
void hmap_Shutdown(void);

static void fatal(const char *where)
{
    re_Log("Xbox native device stopped: %s\n",where);
    debugPrint("Xbox native device stopped: %s\n",where);
    abort();
}

void modern_EnumerateDevices(VideoDeviceList *list)
{
    static struct {u16 w,h;u8 bpp,pad;} modes[]={{W,H,16,0},{W,H,32,0}};
    if(!list||list->count>=VIDEO_DEVICES)return;
    u32 n=list->count++;
    list->driverType[n]=VIDEO_DRIVER_MODERN;
    list->ddrawDevice[n]=0;list->modes[n]=modes;list->numModes[n]=2;
    strcpy(list->devices[n].name,"Xbox NV2A");
}
int modern_SelectByName(const VideoDeviceList *list,const char *name)
{
    if(!list||!name||strcmp(name,"nv2a"))return -1;
    for(u32 i=0;i<list->count;++i)if(list->driverType[i]==VIDEO_DRIVER_MODERN)return (int)i;
    return -1;
}

static bool valid_mode(s16 w,s16 h,u32 bpp,s16 top,s16 bottom)
{
    return w==W&&h>0&&top>=0&&bottom>=0&&(s32)h+top+bottom==H&&
        ((bpp&255)==16||(bpp&255)==32);
}

#if defined(XHD_DEVICE)
static bool show(unsigned picture){return xbox_NvHdShow(picture);}
#define show_flip show
// A return from full-width flight to the original N64 frontend must not leave
// the old world in its side margins. Preserve A/B's central authored pictures.
static bool hd_frontend_bars(void){
    XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,XBOX_RASTER_W,XBOX_RASTER_H}};
    D3DTLVERTEX v[12]={0};const unsigned a[2]={0,XHS_RIGHT},b[2]={XHS_LEFT,XBOX_RASTER_W};
    for(unsigned side=0;side<2;++side){const unsigned x[6]={a[side],b[side],a[side],b[side],b[side],a[side]};
        const unsigned y[6]={0,0,XBOX_RASTER_H,0,XBOX_RASTER_H,XBOX_RASTER_H};
        for(unsigned k=0;k<6;++k)v[side*6+k]=(D3DTLVERTEX){(f32)x[k],(f32)y[k],0,1,0xff000000,0,0,0};}
    for(unsigned i=0;i<2;++i)if(!xbox_NvBeginPicture(i,false,0)||!xbox_NvDrawTL(v,12,&s,NULL)||!xbox_NvEndExtra())return false;
    return show(front);
}
#else
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
#define XBOX_FINAL_SHOW_COPY(p) (game_flip?xbox_NvCopyForFinalShow(p):xbox_NvCopyPictureToBack(p))
static bool show_impl(unsigned picture,bool game_flip)
#else
#define XBOX_FINAL_SHOW_COPY xbox_NvCopyPictureToBack
static bool show(unsigned picture)
#endif
{
#if defined(RS3D_NV2A_PRESENT_PHASES)
    if(xbox_RdetailShowActive()){
        if(!xbox_NvBeginDisplay())return false;
        uint64_t t=xbox_RdetailNow();
        if(!XBOX_FINAL_SHOW_COPY(picture))return false;
        xbox_RdetailShowCopy(xbox_RdetailNow()-t);
        return xbox_NvPresent();
    }
#endif
    return xbox_NvBeginDisplay()&&XBOX_FINAL_SHOW_COPY(picture)&&xbox_NvPresent();
}
#undef XBOX_FINAL_SHOW_COPY
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
// Initial mode, shell uploads and repaint retain their original quad.
static bool show(unsigned picture){return show_impl(picture,false);}
static bool show_flip(unsigned picture){return show_impl(picture,true);}
#else
#define show_flip show
#endif
#endif
u8 modern_SetMode(s16 w,s16 h,u32 bpp,s16 top,s16 bottom,u32 vsync)
{
    // Width, height and bpp here always describe the original CPU lock ABI;
    // the physical Xbox device may be a separately verified native HD target.
    (void)vsync;
    if(!up||locked||!valid_mode(w,h,bpp,top,bottom))return 0;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    xbox_NvLeaseBarrier(XBOX_LEASE_MODE);
#endif

#if defined(XHD_DEVICE)
    if(!xbox_NvHdQuiesce())return 0;
    const bool next_domain=__atomic_load_n(&hd_pending_domain,__ATOMIC_ACQUIRE)!=0;
    const bool switch_domain=next_domain!=xbox_HdIsMission();
#endif
    const bool changed=mode.width!=w||mode.bpp!=(bpp&255);
    if(changed){
        unsigned bytes=N*((bpp&255)/8);
        unsigned back_bytes=bytes;
#if defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
        // Front upload and back readback cannot overlap: the original HAL
        // holds the same render and framebuffer semaphores until unlock
        // returns. Every subsequent valid back lock refills from its target.
        // Allocate at least the full RGBA upload size in either logical mode.
        back_bytes=N*4;
#endif
        uint8_t *a=calloc(1,bytes),*b=calloc(1,back_bytes);
        if(!a||!b){free(a);free(b);return 0;}
        free(soft);free(back_copy);soft=a;back_copy=b;
        for(unsigned i=0;i<2;++i)
            if(!xbox_NvBeginPicture(i,true,0xff000000)||!xbox_NvEndExtra())fatal("mode clear");
        front=0;front_stale=false;
    }
    mode.width=w;mode.height=h;mode.top=top;mode.bottom=bottom;mode.bpp=bpp&255;
    g_menuScaleD3D.width=w;g_menuScaleD3D.modeHeight=H;
    menuScale_Pick(w,H);
#if defined(XHD_DEVICE)
    if(changed&&!show(front))fatal("initial display");
    if(!changed&&switch_domain&&!next_domain){
        if(!hd_frontend_bars())fatal("native frontend margins");
        front_stale=true;
    }
    if(!xbox_NvHdQuiesce())return 0;
    // hal_InitCommon follows successful modern_SetMode, and only sees a
    // layout whose surface transactions are complete. Pending alone has no effect.
    __atomic_store_n(&hd_committed_domain,(unsigned)next_domain,__ATOMIC_RELEASE);
    if(changed||switch_domain)modern_ResetState(); // initial viewport reads the just-committed physical domain
#else
    if(changed){modern_ResetState();if(!show(front))fatal("initial display");}
#endif
    return 1;
}

u8 modern_Init(s16 w,s16 h,u32 bpp,s16 top,s16 bottom,u32 vsync,u32 api)
{
    if(up||api!=0||!valid_mode(w,h,bpp,top,bottom))return 0;
    if(!modern_AllocVerts())return 0;
    if(!(u8)hmap_Init()){modern_FreeVerts();return 0;}
    if(!xbox_NvInitPictures()){hmap_Shutdown();modern_FreeVerts();return 0;}
    // Only original game rendering options are supported by this backend.
    g_modernOptions=(ModernOptions){.filter=MODERN_FILTER_ORIGINAL};
#if !defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
    rgba=malloc(N*4);
    if(!rgba){xbox_NvShutdown();hmap_Shutdown();modern_FreeVerts();return 0;}
#endif
#if !defined(XHD_LAZY_FULL)
    if(!xbox_NvTextureCreate(&shell,W,H,NULL,0)){
#if !defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
        free(rgba);rgba=NULL;
#endif
        xbox_NvShutdown();hmap_Shutdown();modern_FreeVerts();return 0;
    }
#endif
    up=true;
    if(!modern_SetMode(w,h,bpp,top,bottom,vsync)){modern_Shutdown();return 0;}
    return 1;
}
void modern_Shutdown(void)
{
    if(!up)return;
    if(locked)fatal("shutdown while locked");
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    xbox_NvLeaseBarrier(XBOX_LEASE_SHUTDOWN);
#endif

    modern_TexDestroyPending();
    xbox_NvTextureDestroy(&shell);
    if(!xbox_NvShutdown())fatal("GPU shutdown");
    hmap_Shutdown();modern_FreeVerts();free(soft);free(back_copy);
#if !defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
    free(rgba);rgba=NULL;
#endif
    soft=back_copy=NULL;memset(&mode,0,sizeof mode);up=false;
#if defined(XHD_DEVICE)
    __atomic_store_n(&hd_committed_domain,0u,__ATOMIC_RELEASE); // preserve next requested domain
#endif
}
void modern_Flip(void)
{
    if(!up||locked)fatal("flip without available pictures");
    front^=1;
#if defined(RS3D_NV2A_PROFILE)
    DWORD flip_start=GetTickCount();
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
    xbox_RdetailShowScope(1);
#endif
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    if(!xbox_NvShowOwnedFinal(front))fatal("flip");
#else
    if(!show_flip(front))fatal("flip");
#endif
#if defined(RS3D_NV2A_PRESENT_PHASES)
    xbox_RdetailShowScope(0);
#endif
    front_stale=true;
#if defined(RS3D_NV2A_PROFILE)
    DWORD now=GetTickCount();
    profile.flip_ms+=now-flip_start;
    if(!profile.window_start)profile.window_start=flip_start;
    if(++profile.frames==30){
        re_Log("TEST NV2A PROFILE tick %u span %u flips %u submits %u draws %u packets %u tris %u %u rejected %u ms %u %u %u %u",
            (uint32_t)now,(uint32_t)(now-profile.window_start),profile.frames,profile.submits,profile.draws,
            profile.packets,profile.input,profile.output,profile.clipped,profile.begin_ms,
            profile.submit_ms,profile.end_ms,profile.flip_ms);
#if defined(RS3D_NV2A_DETAIL_PROFILE)
        xbox_RdetailEmit((uint32_t)now);
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
        XboxFinalLeaseStats l=xbox_NvLeaseStats();
        re_Log("TEST NV2A FINAL LEASE tick %u authored %u fast %u sync %u early %u drains %u ack %u retired %u handoff %u pauses %u scope %u", (uint32_t)now,l.attempts,l.fast,l.sync,l.early,l.drains,l.admitted,l.retired,l.handoffs,l.blocked,l.scopeEnds);
#endif

#endif
#if defined(RS3D_NV2A_NATIVE_INDEX8)
        XboxIndex8Stats pi=xbox_NvIndex8Stats();
        re_Log("TEST INDEX8 live/created/freed/uploaded %u %u %u %u owned pages rgbaEquivalent/indexed/peakSaved %u %u %u",
           pi.live,pi.created,pi.freed,pi.uploads,pi.original_pages,pi.index_pages,pi.peak_saved_pages);
#endif
#if defined(XHD_DEVICE)
        XboxHdPresentStats h=xbox_NvHdStats();
        re_Log("TEST NATIVE HD tick %u domain %u width %u height %u requests %u retired %u selected %08x observed_vbl %u interval1 %u interval2 %u interval3plus %u uncertain %u maxout %u cow %u whole %u",
            (u32)now,(u32)xbox_HdIsMission(),(u32)XBOX_RASTER_W,(u32)XBOX_RASTER_H,h.issued,h.retired,h.last_bus,h.last_observed_vbl,h.one,h.two,h.many,h.unknown,h.max_pending,h.native_copy,h.whole_remap);
#endif
        memset(&profile,0,sizeof profile);
        profile.window_start=now;
    }
#endif
}
static const XboxNvTexture *resolve(u16 tex,void *context)
{
    (void)context;return xbox_BgfxTexture(modern_TexBind(tex));
}
void modern_Submit(const ModernVert *v,u32 count,ModernDraw *draws,u32 drawCount,
                   const f32 *lightRows,u32 rows,u8 lightMode,const ModernRt *rt)
{
    (void)lightRows;(void)rows;
    if(!up||locked||lightMode!=MODERN_LIGHT_ORIGINAL||!rt||rt->texels||
        rt->ao||modern_drawingEyes)fatal("unsupported frame contract");
#if defined(XBOX_HW_SUBMIT)
    /* CPU-side begin bracket includes original pending texture destruction.
     * Empty lists still close the gather, but submit no packets or GPU work. */
    const uint64_t hwBeforeBegin=xbox_HwProfileNow();
    uint64_t hwAfterBegin,hwAfterDraws;
#endif
    modern_TexDestroyPending();
    if(!count&&!drawCount){
#if defined(XBOX_HW_SUBMIT)
        const uint64_t now=xbox_HwProfileNow();
        xbox_HwProfileSubmit(hwBeforeBegin,now,now,now,0,0,0,0,0);
#endif
        return;
    }
    XboxModernSubmitStats stats;
    // Same two color pictures and shared depth as modern_dev.c. Original
    // display-list clears are emitted as real ordered draws, not added here.
#if defined(RS3D_NV2A_PROFILE)
    DWORD t0=GetTickCount();
    if(!profile.window_start)profile.window_start=t0;
    if(!xbox_NvBeginPicture(front^1,false,0))fatal("ordered display-list begin");
#if defined(XBOX_HW_SUBMIT)
    hwAfterBegin=xbox_HwProfileNow();
#endif
    DWORD t1=GetTickCount();
#ifdef XBOX_SUBMIT_PHASE_OBSERVER
    xbox_sp_open((uint32_t)t1);
#endif
    if(!xbox_ModernSubmitDraws(v,count,draws,drawCount,resolve,NULL,&stats)){
#ifdef XBOX_SUBMIT_PHASE_OBSERVER
        xbox_sp_close(0,0,0,0,0);
#endif
        fatal("ordered display-list submission");
    }
#if defined(XBOX_HW_SUBMIT)
    hwAfterDraws=xbox_HwProfileNow();
#endif
    DWORD t2=GetTickCount();
#ifdef XBOX_SUBMIT_PHASE_OBSERVER
    xbox_sp_close(1,(uint32_t)t2,stats.inputTriangles,stats.outputTriangles,stats.packets);
#endif
    if(!xbox_NvEndExtra())fatal("ordered display-list end");
#if defined(XBOX_HW_SUBMIT)
    xbox_HwProfileSubmit(hwBeforeBegin,hwAfterBegin,hwAfterDraws,xbox_HwProfileNow(),
                         stats.inputTriangles,stats.outputTriangles,stats.clippedAway,stats.packets,stats.textureBinds);
#endif
    DWORD t3=GetTickCount();
    ++profile.submits;profile.draws+=drawCount;profile.packets+=stats.packets;
    profile.input+=stats.inputTriangles;profile.output+=stats.outputTriangles;
    profile.clipped+=stats.clippedAway;profile.begin_ms+=t1-t0;
    profile.submit_ms+=t2-t1;profile.end_ms+=t3-t2;
#elif defined(XBOX_HW_SUBMIT)
    /* Identical strict order/fatal policy to the short-circuit expression.
     * Positive CPU API returns are not evidence of physical GPU retirement. */
    if(!xbox_NvBeginPicture(front^1,false,0))fatal("ordered display-list submission");
    hwAfterBegin=xbox_HwProfileNow();
    if(!xbox_ModernSubmitDraws(v,count,draws,drawCount,resolve,NULL,&stats))fatal("ordered display-list submission");
    hwAfterDraws=xbox_HwProfileNow();
    if(!xbox_NvEndExtra())fatal("ordered display-list submission");
    xbox_HwProfileSubmit(hwBeforeBegin,hwAfterBegin,hwAfterDraws,xbox_HwProfileNow(),
                         stats.inputTriangles,stats.outputTriangles,stats.clippedAway,stats.packets,stats.textureBinds);
#else
    if(!xbox_NvBeginPicture(front^1,false,0)||
       !xbox_ModernSubmitDraws(v,count,draws,drawCount,resolve,NULL,&stats)||
       !xbox_NvEndExtra())fatal("ordered display-list submission");
#endif
}
static bool read_picture(unsigned pic,uint8_t *dest)
{
    u32 pitch=0;const uint32_t *p=xbox_NvReadPicture(pic,&pitch);
    if(!p||pitch<W*4)return false;
    for(unsigned y=0;y<H;++y)
        for(unsigned x=0;x<W;++x){
#if defined(XHD_DEVICE)
            if(pitch!=XBOX_RASTER_W*4)return false;
            const unsigned px=XHS_LEFT+xbox_HdLogicalCenter(x),py=xbox_HdLogicalCenter(y);
            u32 c=*(const uint32_t*)((const uint8_t*)p+py*pitch+px*4);
#else
            u32 c=*(const uint32_t*)((const uint8_t*)p+y*pitch+x*4);
#endif
            unsigned i=y*W+x;
            if(mode.bpp==16)((u16*)dest)[i]=(u16)(((c>>8)&0xf800)|((c>>5)&0x07e0)|((c>>3)&0x001f));
            else ((u32*)dest)[i]=c&0xffffff;
        }
    return true;
}
u8 modern_LockFrameBuffer(u8 back,HalFrameBufferInfo *info)
{
    if(!up||locked||!info)return 0;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    xbox_NvLeaseBarrier(XBOX_LEASE_LOCK);
#endif

    uint8_t *p=back?back_copy:soft;
    // Match upstream modern_dev.c: the CPU front mirror stays authoritative
    // across shell locks/uploads, and is stale only after the GPU flips a
    // different picture into front. Back locks always read the real back.
    if (back) {
        if (!read_picture(front^1,p)) return 0;
    } else if (front_stale) {
        if (!read_picture(front,p)) return 0;
        front_stale=false;
    }
#if defined(XHD_DEVICE)
    // Existing HAL framebuffer/render semaphores serialize this snapshot. The
    // next back lock always rereads actual picture B, so its CPU scratch is free.
    if(!back)memcpy(back_copy,soft,N*(mode.bpp/8));
#endif
    locked=true;locked_back=back!=0;
    memset(info,0,sizeof *info);
    info->pixels=p;info->width=mode.width;info->height=mode.height;
    info->pitch=W*mode.bpp/8;info->flags=4;info->bpp=(u8)mode.bpp;
    if(mode.bpp==16){info->rShift=11;info->rBits=5;info->gShift=5;info->gBits=6;info->bBits=5;}
    else {info->rShift=16;info->gShift=8;info->rBits=info->gBits=info->bBits=8;}
    return 1;
}
u8 modern_UnlockFrameBuffer(void)
{
    if(!locked)return 0;
    locked=false;if(locked_back)return 1;
#if defined(RS3D_NV2A_SHARED_SHELL_SCRATCH)
    // The front mirror stays authoritative and unmodified. Only the inactive
    // back mirror is scratch; the synchronous native update does not retain it.
    uint8_t *rgba=back_copy;
#endif
#if defined(XHD_DEVICE)
    unsigned changed=xbox_HdDirtyRGBA(soft,back_copy,rgba,N,mode.bpp);
    if(changed){
#if defined(XHD_LAZY_FULL)
        // This texture is private to this synchronous draw. Never overwrite an
        // unresolved owner, and never reinterpret an allocation refusal as a
        // successful front-buffer update. Both CPU lock mirrors are unchanged.
        if(shell.memory)fatal("unretired native full shell overlay");
        if(!xbox_NvTextureCreate(&shell,W,H,NULL,0))fatal("native full shell overlay allocation");
#endif
        XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_TEXTURE,.alpha_test=true,.rgba_write_mask=15,
            .clamp_u=true,.clamp_v=true,.linear_filter=false,.scissor={XHS_LEFT,0,XHS_RIGHT-XHS_LEFT,XBOX_RASTER_H}};
        const D3DTLVERTEX q[]={{XHS_LEFT,0,0,1,0xffffffff,0,0,0},{XHS_RIGHT,0,0,1,0xffffffff,0,1,0},
            {XHS_LEFT,XBOX_RASTER_H,0,1,0xffffffff,0,0,1},{XHS_RIGHT,0,0,1,0xffffffff,0,1,0},
            {XHS_RIGHT,XBOX_RASTER_H,0,1,0xffffffff,0,1,1},{XHS_LEFT,XBOX_RASTER_H,0,1,0xffffffff,0,0,1}};
        if(!xbox_NvTextureUpdate(&shell,0,0,W,H,rgba,W*4)||!xbox_NvBeginPicture(front,false,0)||
           !xbox_NvDrawTL(q,6,&s,&shell)||!xbox_NvEndExtra())fatal("native shell dirty overlay");
    }
    if(!show(front))fatal("native shell show");
#if defined(XHD_LAZY_FULL)
    if(changed){
        // EndExtra drained FIFO+graphics and closed the picture write, and
        // show accepted its independent color slot. On a refused operation
        // the original fatal path retains the backing. Never infer physical
        // retirement from show; scanout does not read this texture.
        xbox_NvTextureDestroy(&shell);
        if(shell.memory)fatal("native full shell overlay retirement");
    }
#endif
    return 1;
#else
    for(unsigned i=0;i<N;++i){
        u8 *d=rgba+i*4;
        if(mode.bpp==16){
            u32 c=((const u16*)soft)[i],r=c>>11,g=c>>5&63,b=c&31;
            d[0]=(u8)(r<<3|r>>2);d[1]=(u8)(g<<2|g>>4);d[2]=(u8)(b<<3|b>>2);
        }else{
            u32 c=((const u32*)soft)[i];d[0]=(u8)(c>>16);d[1]=(u8)(c>>8);d[2]=(u8)c;
        }
        d[3]=255;
    }
    XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_TEXTURE,.rgba_write_mask=15,
        .clamp_u=true,.clamp_v=true,.scissor={0,0,W,H}};
    const D3DTLVERTEX quad[]={
        {0,0,0,1,0xffffffff,0,0,0},{W,0,0,1,0xffffffff,0,1,0},{0,H,0,1,0xffffffff,0,0,1},
        {W,0,0,1,0xffffffff,0,1,0},{W,H,0,1,0xffffffff,0,1,1},{0,H,0,1,0xffffffff,0,0,1}};
    if(!xbox_NvTextureUpdate(&shell,0,0,W,H,rgba,W*4)||
        !xbox_NvBeginPicture(front,false,0)||!xbox_NvDrawTL(quad,6,&s,&shell)||
        !xbox_NvEndExtra()||!show(front))fatal("shell upload");
    return 1;
#endif
}
u8 modern_SetGamma(f32 gamma)
{
    if(!up||!isfinite(gamma))return 0;
#if defined(RS3D_NV2A_DEFER_AUTHORED_PRESENT)
    xbox_NvLeaseBarrier(XBOX_LEASE_GAMMA);
#endif

    f32 power=gamma>0.05f?1.3f/gamma:1;
    GAMMA_RAMP_ENTRY lut[256];
    for(unsigned i=0;i<256;++i){
        u8 c=(u8)(255.0f*powf((f32)i/255,power)+0.5f);
        lut[i].red=lut[i].green=lut[i].blue=c;
    }
    XVideoSetGammaRamp(0,lut,256);return 1;
}
int modern_Antialiasing(void){return 0;}
int modern_SizePending(void){return 0;} // fixed-size exclusive console output
int modern_OptionsPending(void){
    ModernOptions o=modern_Used();
    return o.samples||o.filter!=MODERN_FILTER_ORIGINAL||o.lighting!=MODERN_LIGHT_ORIGINAL||o.ao||o.fog||o.reflections;
}
void modern_ShellResize(void){} // no desktop window or dynamic logical resize
void modern_Repaint(void){if(up&&!locked&&!show(front))fatal("repaint");}
#endif
