// Included only by render_detail.c in an explicitly instrumented build.
// No renderer state, pointers, GPU writes, allocation, sleep, or scheduling.
typedef struct {
    uint32_t invalid,eligible,chosen,good,drop,in,out,runs,packets,verts,fences,stamps,kernel_ms;
    uint64_t total,q[XSP_COUNT];
} XboxSubmitPhaseSample;
static XboxSubmitPhaseSample sp_window,sp_one;
static uint32_t sp_seq,sp_depth,sp_chosen,sp_bad,sp_phase,sp_ms;
static uint64_t sp_start,sp_last;
unsigned xbox_sp_gate;
static void sp_u32(uint32_t *dst,uint32_t value){
    if(value>UINT32_MAX-*dst){sp_window.invalid=1;*dst=UINT32_MAX;}else *dst+=value;
}
static void sp_u64(uint64_t *dst,uint64_t value){
    if(value>UINT64_MAX-*dst){sp_window.invalid=1;*dst=UINT64_MAX;}else *dst+=value;
}
static void sp_advance(uint64_t now){
    if(sp_one.stamps==UINT32_MAX){sp_bad=1;return;}
    ++sp_one.stamps;
    if(now<sp_last){sp_bad=1;return;}
    // Telescopes to now-start for every accepted observation. No time from
    // an unsampled call, sibling draw, prior window or independent clock.
    sp_one.q[sp_phase]+=now-sp_last;sp_last=now;
}
void xbox_sp_open(uint32_t kernel_ms){
    if(sp_depth++){sp_bad=1;xbox_sp_gate=0;return;}
    uint32_t k=sp_seq++;sp_chosen=(k%32u)==(((k/32u)*13u)%32u);
    sp_bad=0;if(!sp_chosen)return;
    sp_one=(XboxSubmitPhaseSample){0};sp_ms=kernel_ms;sp_phase=XSP_PREFLIGHT;
    sp_start=sp_last=xbox_RdetailNow();sp_one.stamps=1;xbox_sp_gate=1;
}
void xbox_sp_mark(unsigned phase){
    if(!xbox_sp_gate||phase>=XSP_COUNT){sp_bad=1;return;}
    sp_advance(xbox_RdetailNow());sp_phase=phase;if(phase==XSP_FENCE)++sp_one.fences;else if(phase==XSP_STATE)++sp_one.runs;
}
void xbox_sp_packet_open(uint32_t n){
    if(xbox_sp_gate!=1||sp_phase!=XSP_CLIP||!n||UINT32_MAX-sp_one.verts<n){sp_bad=1;return;}
    ++sp_one.packets;sp_one.verts+=n;xbox_sp_mark(XSP_CHECK);xbox_sp_gate=2;
}
void xbox_sp_packet_close(void){
    if(xbox_sp_gate!=2||sp_phase!=XSP_DRIVER){sp_bad=1;return;}
    xbox_sp_mark(XSP_CLIP);xbox_sp_gate=1;
}
void xbox_sp_close(unsigned ok,uint32_t kernel_ms,uint32_t in,uint32_t out,uint32_t packets){
    if(!sp_depth)return;
    if(--sp_depth)return;
    sp_u32(&sp_window.eligible,1);if(!sp_chosen)return;
    sp_u32(&sp_window.chosen,1);
    if(!ok||xbox_sp_gate!=1||sp_bad||packets!=sp_one.packets||out>UINT32_MAX/3u||out*3u!=sp_one.verts)sp_bad=1;
    if(!sp_bad){sp_advance(xbox_RdetailNow());if(sp_last<sp_start||sp_one.stamps!=2ull+2ull*sp_one.runs+4ull*sp_one.packets+2ull*sp_one.fences)sp_bad=1;}
    xbox_sp_gate=0;
    if(sp_bad){sp_u32(&sp_window.drop,1);return;}
    sp_u32(&sp_window.good,1);sp_u32(&sp_window.in,in);sp_u32(&sp_window.out,out);sp_u32(&sp_window.packets,sp_one.packets);
    sp_u32(&sp_window.runs,sp_one.runs);sp_u32(&sp_window.verts,sp_one.verts);sp_u32(&sp_window.fences,sp_one.fences);sp_u32(&sp_window.stamps,sp_one.stamps);
    sp_u32(&sp_window.kernel_ms,kernel_ms-sp_ms);sp_u64(&sp_window.total,sp_last-sp_start);
    for(unsigned j=0;j<XSP_COUNT;++j)sp_u64(&sp_window.q[j],sp_one.q[j]);
}
static XboxSubmitPhaseSample sp_take(void){
    if(sp_depth){sp_bad=1;xbox_sp_gate=0;} // Reentrant flip: never split a sample across reports.
    XboxSubmitPhaseSample v=sp_window;sp_window=(XboxSubmitPhaseSample){0};return v;
}
