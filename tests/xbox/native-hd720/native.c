// Donor-free real native 720p graphics/ownership test. No file, game, audio,
// video decoder, emulator framebuffer write or EEPROM write. Capture is raw
// hardware-selected scanout: the game port itself is a separate qualification.
#include <windows.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/nv2a_draw.h"
#include "xbox/hd720_slots.h"
#include "xbox/hd720_sdk.h"
bool hd_fixture_begin(unsigned slot,bool clear,uint32_t color);
bool hd_fixture_end(void);
void hd_fixture_fence(void);
enum{MAGIC,VERSION,ENCODER,LISTED,SET_SUCCESS,W,H,BPP,HZ,TOTAL_PAGES,FREE_BEFORE,FREE_AFTER,COLOR_PITCH,Z_PITCH,COLOR_SIZE,COLOR_ALLOC,Z_ALLOC,DEBUG_ALLOC,EXTRAS,COLOR_COUNT,DEBUG_BUS,Z_BUS,BUS0,BUS1,BUS2,FIRST_SCAN,SHOWS,RETIREMENTS,CURRENT_PIX,SCAN_PIX,PRIOR_PIX,COW_COPIES,COW_FULL,PLACE,RENDER_RECTS,LAST_BUS,LAST_VBL,DEBUG_HANDOFF,SHUTDOWN,PHASE,COLOR_FMT,Z_FMT,WORDS};
volatile uint32_t xbox_hd720_receipt[WORDS],xbox_hd720_failure[8],xbox_hd720_trace[8][8];
#define R xbox_hd720_receipt
enum{TEST_BOOT=0x424f4f54,TEST_LIVE=0x4c495645,TEST_READY=0x48444642,TEST_PASS=0x50415353,TEST_FAIL=0x4641494c};
static unsigned f;
static XboxHdSlots owner;
static pb_present_ring_receipt read_ring(void){
    pb_present_ring_receipt q={0};pb_get_present_ring_receipt(&q);return q;
}
static void bad(uint32_t code,uint32_t x,uint32_t y,uint32_t got,uint32_t want){
    xbox_hd720_failure[0]=code;xbox_hd720_failure[1]=f;xbox_hd720_failure[2]=x;xbox_hd720_failure[3]=y;
    xbox_hd720_failure[4]=got;xbox_hd720_failure[5]=want;
    xbox_hd720_failure[6]=VIDEOREG(0x00600800u)&0x03ffffffu;xbox_hd720_failure[7]=R[PHASE];
    R[PHASE]=TEST_FAIL;for(;;)Sleep(1000);
}
#define NEED(v,c) do{if(!(v))bad((c),0,0,0,1);}while(0)
typedef struct{unsigned base,marks,valid;} Tag;
static Tag img[2],previous;
static const unsigned logical[]={0,1,1,0,0,1,1,0};
static uint32_t col(unsigned b,unsigned k){
    static const uint32_t common[]={0xff172b40u,0xff3861abu,0xff68a537u,0xffffb91au,0xfff046a4u,0xff00e4f4u,0xffeeeeddu};
    return common[k]^(b*0x00070311u);
}
static bool box(unsigned x,unsigned y,unsigned l,unsigned t,unsigned r,unsigned b){return x>=l&&x<r&&y>=t&&y<b;}
static uint32_t expect(Tag a,unsigned x,unsigned y){
    if(x==1279&&y==719)return col(a.base,3);
    if(y==703&&x>=1173&&x<1279)return col(a.base,4);
    if(y>=553&&y<622&&x>=997&&x<1013&&((x-997)&1)==0)return col(a.base,5);
    for(unsigned j=2;j<=7;++j)if((a.marks&(1u<<j))&&box(x,y,184+19*j,493+3*j,215+19*j,506+3*j))return col(j,6);
    if(box(x,y,41,59,738,437))return col(a.base,1);
    if(box(x,y,648,181,1191,510))return col(a.base,2);
    return col(a.base,0);
}
static void verify(unsigned slot,Tag t,unsigned counter,unsigned code){
    NEED(slot<3&&t.valid,code);const volatile uint32_t *p=pb_hd_slot_cpu(slot);NEED(p,code+1);
    unsigned n=0;for(unsigned y=0;y<XHD_H;++y)for(unsigned x=0;x<XHD_W;++x){
        uint32_t a=p[n++],b=expect(t,x,y);if(a!=b)bad(code+2,x,y,a,b);
    }R[counter]+=n;
}
static void rect(unsigned l,unsigned t,unsigned r,unsigned b,float z,uint32_t c,bool depth){
    XboxNvState s={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,XHD_W,XHD_H},
        .depth=depth?XBOX_NV_DEPTH_LESS:XBOX_NV_DEPTH_OFF,.depth_write=depth};
    float xy[6][2]={{l,t},{r,t},{l,b},{r,t},{r,b},{l,b}};
    D3DTLVERTEX v[6];for(unsigned i=0;i<6;i++)v[i]=(D3DTLVERTEX){xy[i][0],xy[i][1],z,1,c,0,0,0};
    NEED(xbox_NvDrawTL(v,6,&s,NULL),62);++R[RENDER_RECTS];
}
static void base_draw(unsigned k){
    rect(41,59,738,437,0.30f,col(k,1),true);
    rect(648,181,1191,510,0.75f,col(k,2),true); // farther, deliberately drawn second
    rect(1173,703,1279,704,0.5f,col(k,4),false);
    rect(1279,719,1280,720,0.5f,col(k,3),false);
    for(unsigned i=0;i<8;++i)rect(997+2*i,553,998+2*i,622,0.5f,col(k,5),false);
}
static unsigned pages(bool total){MM_STATISTICS q={.Length=sizeof q};NEED(NT_SUCCESS(MmQueryStatistics(&q)),9);return total?q.TotalPhysicalPages:q.AvailablePages;}
int main(void){
    R[MAGIC]=0x48443732;R[VERSION]=1;R[PHASE]=TEST_BOOT;
    R[ENCODER]=XVideoGetEncoderSettings();VIDEO_MODE vm;void *cursor=NULL;
    while(XVideoListModes(&vm,32,60,&cursor))if(vm.width==1280&&vm.height==720&&vm.bpp==32&&vm.refresh==60)R[LISTED]=1;
    R[TOTAL_PAGES]=pages(true);R[FREE_BEFORE]=pages(false);
    R[SET_SUCCESS]=!!XVideoSetMode(1280,720,32,60);
    vm=XVideoGetMode();R[W]=vm.width;R[H]=vm.height;R[BPP]=vm.bpp;R[HZ]=vm.refresh;
    NEED(R[TOTAL_PAGES]==16384,10);NEED((R[ENCODER]&VIDEO_MODE_720P)&&R[LISTED]&&R[SET_SUCCESS],11);
    NEED(R[W]==1280&&R[H]==720&&R[BPP]==32&&R[HZ]==60,12);
    NEED(xbox_NvInit(),13);
    XboxHdLayout l;NEED(pb_hd_layout(&l),14);
    R[FREE_AFTER]=pages(false);R[COLOR_PITCH]=l.color_pitch;R[Z_PITCH]=l.z_pitch;R[COLOR_SIZE]=l.color_size;
    R[COLOR_ALLOC]=l.primary_allocation;R[Z_ALLOC]=l.z_allocation;R[DEBUG_ALLOC]=l.debug_allocation;
    R[EXTRAS]=l.extra_buffers;R[COLOR_COUNT]=l.color_count;R[DEBUG_BUS]=l.debug_bus;R[Z_BUS]=l.z_bus;
    R[COLOR_FMT]=l.color_fmt;R[Z_FMT]=l.z_fmt;
    pb_present_ring_receipt r=read_ring();NEED(xbox_HdInit(&owner,&r),15);
    for(unsigned i=0;i<3;++i)R[BUS0+i]=r.fb_bus[i];R[FIRST_SCAN]=r.scanout_bus;R[PHASE]=TEST_LIVE;
    uint32_t lastbus=0;
    for(f=0;f<8;++f){
        unsigned j=logical[f];bool full=(f==0||f==1||f==5||f==6);bool repaint=f==4;
        r=read_ring();NEED(xbox_HdPoll(&owner,&r)==XHD_GO,20);
        NEED(!pb_hd_target(owner.scan)&&pb_hd_enqueue(owner.scan)==0&&!pb_hd_copy_visible(owner.scan,owner.scan),21);
        if(repaint)NEED(xbox_HdShowPlan(&owner,&r,j)==2,22);
        XboxHdWrite p;NEED(xbox_HdPlan(&owner,&r,j,full,&p)==XHD_GO&&xbox_HdBegin(&owner,&r,&p),23);
        NEED(p.dst!=owner.scan&&p.dst!=owner.pic[j^1]&&xbox_HdShowPlan(&owner,&r,j)==XHD_BAD,24);
        if(p.copy){NEED(pb_hd_copy_visible(p.dst,p.oldslot),25);++R[COW_COPIES];}
        else if(p.dst!=p.oldslot){NEED(p.whole,26);++R[COW_FULL];}
        else ++R[PLACE];
        NEED(hd_fixture_begin(p.dst,full,col(f,0)),27);
        if(full){base_draw(f);img[j]=(Tag){f,0,1};}
        else if(!repaint){rect(184+19*f,493+3*f,215+19*f,506+3*f,0.5f,col(f,6),false);img[j].marks|=(1u<<f);}
        NEED(hd_fixture_end()&&xbox_HdEnd(&owner,&p,true),28);
        verify(owner.pic[j],img[j],CURRENT_PIX,30);
        if(f){r=read_ring();NEED(r.scanout_bus==lastbus&&owner.bus[owner.scan]==lastbus,33);
            verify(owner.scan,previous,PRIOR_PIX,34);r=read_ring();NEED(r.scanout_bus==lastbus,37);}
        r=read_ring();NEED(xbox_HdShowPlan(&owner,&r,j)==XHD_GO,38);
        unsigned slot=owner.pic[j];NEED(pb_hd_enqueue(slot)==1&&xbox_HdIssued(&owner,&r,j),39);++R[SHOWS];
        unsigned before=r.vbl,opub=r.published,oret=r.retired;bool retired=false;
        for(unsigned tick=0;tick<180;++tick){r=read_ring();int n=xbox_HdPoll(&owner,&r);
            if(n==XHD_GO){retired=true;break;}NEED(n==XHD_WAIT,40);pb_wait_for_vbl();}
        NEED(retired&&r.scanout_bus==owner.bus[slot]&&r.scanout_bus!=lastbus&&r.published==(opub+1)%3&&r.retired==(oret+1)%3&&r.label[opub]==slot,41);
        ++R[RETIREMENTS];verify(slot,img[j],SCAN_PIX,42);
        pb_present_ring_receipt stable=read_ring();NEED(stable.scanout_bus==r.scanout_bus&&!stable.debug,45);
        volatile uint32_t *t=xbox_hd720_trace[f];t[0]=j;t[1]=slot;t[2]=r.scanout_bus;t[3]=opub;t[4]=r.published;t[5]=r.retired;t[6]=before;t[7]=r.vbl;
        lastbus=r.scanout_bus;previous=img[j];R[LAST_BUS]=lastbus;R[LAST_VBL]=r.vbl;
    }
    NEED(R[SHOWS]==8&&R[RETIREMENTS]==8&&R[CURRENT_PIX]==7372800&&R[SCAN_PIX]==7372800&&R[PRIOR_PIX]==6451200,50);
    NEED(R[COW_COPIES]==2&&R[COW_FULL]==1&&R[PLACE]==5&&R[RENDER_RECTS]==51,51);
    // Capture-only pause, not a performance sample; no time-based ownership
    // assumption. Stop QMP here, read the actual PCRTC_START pixels, resume.
    R[PHASE]=TEST_READY;Sleep(15000);
    r=read_ring();NEED(xbox_HdPoll(&owner,&r)==XHD_GO&&r.scanout_bus==lastbus,52);
    hd_fixture_fence();pb_show_debug_screen();r=read_ring();NEED(r.debug==1&&r.scanout_bus==l.debug_bus,53);R[DEBUG_HANDOFF]=1;
    pb_hd_forget();NEED(xbox_NvShutdown(),54);r=read_ring();NEED(!r.running,55);R[SHUTDOWN]=1;R[PHASE]=TEST_PASS;
    for(;;)Sleep(1000);
}
