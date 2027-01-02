// Optional buffered on-console measurement; no additional GPU waits, no per-frame I/O.
#include "xbox/hw_profile.h"
#if defined(NXDK) && defined(RS3D_XBOX_HW_PROFILE)
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xboxkrnl/xboxkrnl.h>
#include <pbkit/pbkit.h>
#include "xbox/hd720_device.h"
#ifndef RS3D_XBOX_HW_PROFILE_FRAMES
#define RS3D_XBOX_HW_PROFILE_FRAMES 900
#endif
#if RS3D_XBOX_HW_PROFILE_FRAMES < 60 || RS3D_XBOX_HW_PROFILE_FRAMES > 1800
#error RS3D_XBOX_HW_PROFILE_FRAMES must be 60..1800
#endif
// Separate texture-detail capacity. Counts remain in frame rows even when details overflow.
#define DETAIL_MAX 2048u
typedef struct HwFrameRow {
    uint64_t loop_start,frame_start,frame_end,logic_ticks,hal_build_ticks,
             gather_ticks,decode_ticks,submit_ticks,begin_ticks,draw_ticks,end_ticks,flip_ticks,
             gpu_wait_ticks,vblank_wait_ticks,arena_wait_ticks;
    uint32_t frame,mode,result,lists,submits,rows,runs,refused_calls,refused_rows,refused_triangles,
             input_tris,emitted_tris,clipped_away,packets,texture_binds,
             gpu_waits,vblank_waits,arena_stalls,texture_creates,texture_updates,texture_frees,
             texture_failures,texture_fresh_skips,arena_used_hi,arena_capacity,issued0,issued1,retired0,retired1,
             ram_total,ram_free,ram_min,ram_ok,clock_invalid;
} HwFrameRow;
typedef struct HwTextureEvent { uint32_t row,tag,material,width,height,requested,allocated; } HwTextureEvent;
static HwFrameRow *rows, work;
static HwTextureEvent *events;
static uint32_t event_capacity;
static XboxHwGpuSample gpu0,gpu1;
static bool session,measuring,backend_done;
static uint32_t used,details,overflow,frame_skipped,level_id,craft_id,min_free,ram_errors,clock_invalid_frames,file_seq,raster_width,raster_height,raster_pitch,crt_counter_supported;
static uint64_t loop_start,build_end,flip_start;
static bool have_data;
extern void re_Log(const char*,...);
static void release_buffer(void){free(rows);free(events);rows=NULL;events=NULL;event_capacity=0;}
uint64_t xbox_HwProfileNow(void){return KeQueryPerformanceCounter();}
static uint64_t delta(uint64_t from,uint64_t to){if(from==UINT64_MAX||to==UINT64_MAX||to<from){work.clock_invalid=1;return 0;}return to-from;}
static FILE* next_output(void){
    char name[48];
    for(unsigned tries=0;tries<1000;tries++){
        unsigned id=(file_seq++)%1000u;
        snprintf(name,sizeof name,"E:\\rs3d-hw-%03u.csv",id);
        FILE* prior=fopen(name,"rb");
        if(prior){fclose(prior);continue;}
        FILE* f=fopen(name,"wb");
        if(f)return f;
    }
    return NULL;
}
static void flush_session(void){
    if(!have_data||!used)return;
    FILE* f=next_output();
    if(!f)return; // keep the buffered record; retry on mission exit, not each frame.
    unsigned long long freq=(unsigned long long)KeQueryPerformanceFrequency();
    fprintf(f,"# rs3d_hw_profile_v1,qpc_hz,%llu,level,%u,craft,%u,frames,%u,texture_events,%u,texture_event_capacity,%u,texture_detail_overflow,%u,frame_skipped,%u,ram_failures,%u,clock_invalid_frames,%u,min_available_pages,%u,profile_requested_bytes,%u,raster_width,%u,raster_height,%u,raster_pitch,%u,crt_counter_supported,%u\n",
        freq,level_id,craft_id,used,details,event_capacity,overflow,frame_skipped,ram_errors,clock_invalid_frames,min_free,(unsigned)(RS3D_XBOX_HW_PROFILE_FRAMES*sizeof(HwFrameRow)+event_capacity*sizeof(HwTextureEvent)),raster_width,raster_height,raster_pitch,crt_counter_supported);
    fputs("# GPU/arena/vblank waits are measured CPU intervals within frame phases; do not sum them into a frame budget. HAL flips before rendering the current list.\n",f);
    fputs("frame,mode,result,loop_start,frame_start,frame_end,logic_ticks,hal_build_ticks,gather_ticks,decode_ticks,submit_ticks,begin_ticks,draw_ticks,end_ticks,flip_ticks,gpu_wait_ticks,vblank_wait_ticks,arena_wait_ticks,lists,submits,rows,runs,refused_calls,refused_rows,refused_triangles,input_tris,emitted_tris,clipped_away,packets,texture_binds,gpu_waits,vblank_waits,arena_stalls,texture_creates,texture_updates,texture_frees,texture_failures,texture_fresh_skips,arena_used_hi,arena_capacity,issued0,issued1,retired0,retired1,ram_total,ram_free,ram_min,ram_ok,clock_invalid\n",f);
    for(uint32_t i=0;i<used;i++){
        const HwFrameRow* r=&rows[i];
        // Fixed column order. Cast every 64-bit value to the type consumed by printf.
        fprintf(f,"%u,%u,%u,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
          r->frame,r->mode,r->result,(unsigned long long)r->loop_start,(unsigned long long)r->frame_start,(unsigned long long)r->frame_end,
          (unsigned long long)r->logic_ticks,(unsigned long long)r->hal_build_ticks,(unsigned long long)r->gather_ticks,(unsigned long long)r->decode_ticks,
          (unsigned long long)r->submit_ticks,(unsigned long long)r->begin_ticks,(unsigned long long)r->draw_ticks,(unsigned long long)r->end_ticks,
          (unsigned long long)r->flip_ticks,(unsigned long long)r->gpu_wait_ticks,(unsigned long long)r->vblank_wait_ticks,(unsigned long long)r->arena_wait_ticks);
        const uint32_t fields[]={r->lists,r->submits,r->rows,r->runs,r->refused_calls,r->refused_rows,r->refused_triangles,r->input_tris,
          r->emitted_tris,r->clipped_away,r->packets,r->texture_binds,r->gpu_waits,r->vblank_waits,r->arena_stalls,r->texture_creates,r->texture_updates,
          r->texture_frees,r->texture_failures,r->texture_fresh_skips,r->arena_used_hi,r->arena_capacity,r->issued0,r->issued1,r->retired0,r->retired1,
          r->ram_total,r->ram_free,r->ram_min,r->ram_ok,r->clock_invalid};
        for(unsigned k=0;k<sizeof(fields)/sizeof(fields[0]);k++)fprintf(f,",%u",fields[k]);
        fputc('\n',f);
    }
    fputs("# texture_detail,local_frame_row,tag,material,width,height,requested_bytes,allocated_bytes\n",f);
    for(uint32_t i=0;i<details;i++){
        const HwTextureEvent* e=&events[i];
        fprintf(f,"T,%u,%u,%u,%u,%u,%u,%u\n",e->row,e->tag,e->material,e->width,e->height,e->requested,e->allocated);
    }
    uint32_t hangar[80];xbox_HwHangarSnapshot(hangar);
    fputs("# hangar_snapshot",f);
    for(unsigned h=0;h<80;h++)fprintf(f,",%u",hangar[h]);
    fputc('\n',f);
    fprintf(f,"# complete,frames,%u,texture_events,%u\n",used,details);
    // Only mark exported once the complete buffered payload closed cleanly.
    int bad=ferror(f); int rc=fclose(f); if(!bad&&rc==0){have_data=false;release_buffer();}
}
void xbox_HwProfileMissionBegin(uint32_t level,uint32_t craft){
    if(have_data)flush_session();
    if(have_data)return; // do not discard unsaved measurements
    release_buffer();
    rows=malloc(RS3D_XBOX_HW_PROFILE_FRAMES*sizeof(HwFrameRow));
    if(!rows){re_Log("Hardware profile unavailable: frame buffer allocation failed");return;}
    events=malloc(DETAIL_MAX*sizeof(HwTextureEvent));event_capacity=events?DETAIL_MAX:0;
    level_id=level;craft_id=craft;used=details=overflow=frame_skipped=ram_errors=clock_invalid_frames=0;min_free=UINT32_MAX;
    raster_width=pb_back_buffer_width();raster_height=pb_back_buffer_height();raster_pitch=pb_back_buffer_pitch();
    crt_counter_supported=xbox_HdIsMission()&&raster_width==1280&&raster_height==720;
    session=true;measuring=backend_done=false;loop_start=0;
}
void xbox_HwProfileLoopBegin(void){if(session)loop_start=xbox_HwProfileNow();}
void xbox_HwProfileFrameBegin(void){
    if(!session||used>=RS3D_XBOX_HW_PROFILE_FRAMES)return;
    memset(&work,0,sizeof(work));work.loop_start=loop_start;work.frame_start=xbox_HwProfileNow();
    work.logic_ticks=delta(loop_start,work.frame_start);
    xbox_HwGpuSnapshot(&gpu0);build_end=flip_start=0;backend_done=false;measuring=true;
}
void xbox_HwProfileBeforeEndFrame(void){if(measuring)build_end=xbox_HwProfileNow();}
void xbox_HwProfileFlipBegin(void){if(measuring)flip_start=xbox_HwProfileNow();}
void xbox_HwProfileFlipEnd(void){if(measuring&&flip_start)work.flip_ticks+=delta(flip_start,xbox_HwProfileNow());}
void xbox_HwProfileGather(uint64_t enter,uint64_t decoded,uint64_t beforeSubmit,uint32_t rows_count,uint32_t runs,
                          uint32_t refusedCalls,uint32_t refusedRows,uint32_t refusedTriangles){
    if(!measuring)return;
    work.lists++;work.rows+=rows_count;work.runs+=runs;
    work.refused_calls+=refusedCalls;work.refused_rows+=refusedRows;work.refused_triangles+=refusedTriangles;
    work.gather_ticks+=delta(enter,beforeSubmit);work.decode_ticks+=delta(enter,decoded);
}
void xbox_HwProfileSubmit(uint64_t beforeBegin,uint64_t afterBegin,uint64_t afterDraws,uint64_t afterEnd,
                          uint32_t inputTris,uint32_t emittedTris,uint32_t clippedAway,uint32_t packets,uint32_t textureBinds){
    if(!measuring)return;
    work.submits++;work.submit_ticks+=delta(beforeBegin,afterEnd);
    work.begin_ticks+=delta(beforeBegin,afterBegin);work.draw_ticks+=delta(afterBegin,afterDraws);work.end_ticks+=delta(afterDraws,afterEnd);
    work.input_tris+=inputTris;work.emitted_tris+=emittedTris;work.clipped_away+=clippedAway;
    work.packets+=packets;work.texture_binds+=textureBinds;
}
void xbox_HwTextureEvent(uint32_t tag,uint32_t material,uint32_t width,uint32_t height,uint32_t requested,uint32_t allocated){
    if(!measuring)return;
    if(details>=event_capacity){++overflow;return;}
    events[details++]=(HwTextureEvent){used,tag,material,width,height,requested,allocated};
}
void xbox_HwProfileBackendDone(uint32_t result){
    if(!measuring)return;
    work.result=result;work.frame_end=xbox_HwProfileNow();work.hal_build_ticks=delta(work.frame_start,build_end);
    xbox_HwGpuSnapshot(&gpu1);
    work.gpu_wait_ticks=delta(gpu0.gpu_wait_ticks,gpu1.gpu_wait_ticks);
    work.vblank_wait_ticks=delta(gpu0.vblank_wait_ticks,gpu1.vblank_wait_ticks);
    work.arena_wait_ticks=delta(gpu0.arena_wait_ticks,gpu1.arena_wait_ticks);
#define DIFF(name) work.name=gpu1.name-gpu0.name
    DIFF(gpu_waits);DIFF(vblank_waits);DIFF(arena_stalls);DIFF(texture_creates);DIFF(texture_updates);DIFF(texture_frees);DIFF(texture_failures);DIFF(texture_fresh_skips);
#undef DIFF
    work.arena_used_hi=gpu1.arena_used_hi;work.arena_capacity=gpu1.arena_capacity;
    work.issued0=gpu0.issued;work.issued1=gpu1.issued;work.retired0=gpu0.retired;work.retired1=gpu1.retired;
    backend_done=true;
}
void xbox_HwProfileFrameEnd(uint32_t frame,uint32_t mode){
    if(!measuring)return;
    measuring=false;
    if(!backend_done){++frame_skipped;return;}
    work.frame=frame;work.mode=mode;if(work.clock_invalid)++clock_invalid_frames;
    MM_STATISTICS m={.Length=sizeof m};
    if(NT_SUCCESS(MmQueryStatistics(&m))){work.ram_ok=1;work.ram_total=m.TotalPhysicalPages;work.ram_free=m.AvailablePages;if(m.AvailablePages<min_free)min_free=m.AvailablePages;}
    else {++ram_errors;work.ram_free=UINT32_MAX;}
    work.ram_min=min_free;rows[used++]=work;have_data=true;
    if(used==RS3D_XBOX_HW_PROFILE_FRAMES){session=false;flush_session();}
}
void xbox_HwProfileMissionEnd(void){session=measuring=false;if(have_data)flush_session();else release_buffer();}
#endif
