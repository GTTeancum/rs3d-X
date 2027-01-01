// Genuine 640x480x32 scanout on stock memory. No donor or other media. Twelve
// distinct synthetic frames; do not accept a merely submitted buffer as scanout.
#include <windows.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/nv2a_draw.h"
volatile uint32_t xbox_present_receipt[16];
static void need(bool pass,unsigned code){
    if(pass)return;
    xbox_present_receipt[14]=code;xbox_present_receipt[15]=0x4641494c;
    for(;;)Sleep(1000);
}
static uint32_t scan_addr(void){return VIDEOREG(0x00600800u)&0x03ffffffu;}
static uint32_t base_color(unsigned frame){
    return 0xff000000u | ((frame*17u+3u)<<16) | ((frame*13u+11u)<<8) | (frame*19u+7u);
}
static void draw_pattern(unsigned f){
    const uint32_t outer=base_color(f),inner=outer^0x00ffffffu;
    need(xbox_NvBeginPicture(f&1,true,outer),10);
    const XboxNvState state={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,640,480}};
    D3DTLVERTEX verts[6]={0};
    const float xy[][2]={{160,120},{480,120},{160,360},{480,120},{480,360},{160,360}};
    for(unsigned i=0;i<6;++i)verts[i]=(D3DTLVERTEX){xy[i][0],xy[i][1],0.5f,1,inner,0,0,0};
    need(xbox_NvDrawTL(verts,6,&state,0),11);
    // Rejection during an extra-picture transaction must not enqueue or grant.
    need(!xbox_NvPresent(),12);need(xbox_NvEndExtra(),13);
}
static unsigned verify(const uint32_t *p,uint32_t pitch,unsigned frame,unsigned stop){
    const uint32_t outer=base_color(frame),inner=outer^0x00ffffffu;
    need(p && pitch==2560,stop);
    volatile const uint32_t *v=p;
    unsigned n=0;
    for(unsigned y=9;y<480;y+=32)for(unsigned x=11;x<640;x+=32){
        const uint32_t expect=x>=160&&x<480&&y>=120&&y<360?inner:outer;
        need(v[y*(pitch/4)+x]==expect,stop+1);++n;
    }
    need(v[0]==outer && v[639]==outer && v[479*640]==outer && v[480*640-1]==outer,stop+2);
    return n+4;
}
static uint32_t phys(const void *p){return (uint32_t)MmGetPhysicalAddress((void*)p);}
static void await_selected(uint32_t address,uint32_t after){
    // Test-only. No fabricated VBL, register writes, manual scanout or
    // pointer substitution. Real blanks are allowed to occur before this call.
    for(unsigned i=0;i<24;++i){
        uint32_t a=pb_get_vbl_counter();uint32_t selected=scan_addr();uint32_t b=pb_get_vbl_counter();
        if(a==b && b>after && selected==address)return;
        pb_wait_for_vbl();
    }
    need(false,70);
}
int main(void){
    enum{N=12};uint32_t physical_ring[3]={0},last_address=0;
    // This is a pbkit-owned contiguous CPU mapping, allocated throughout
    // this one init/kill lifetime (never a stale borrowed extra/readback).
    const uint32_t *previous=0;
    xbox_present_receipt[0]=0x50534352;
    need(xbox_NvInitPictures(),1);
    for(unsigned i=0;i<N;++i){
        draw_pattern(i);
        const bool generic=(i==4 || i==8);
        need(generic?xbox_NvBegin(0xff000000u):xbox_NvBeginDisplay(),14);
        if(generic)++xbox_present_receipt[13];
        need(!xbox_NvBeginDisplay(),15); // already open, no second pacing decision
        need(xbox_NvCopyPictureToBack(i&1),16);
        uint32_t pitch=0;const uint32_t *cur=xbox_NvReadBack(&pitch);
        uint32_t *back=(uint32_t*)(void*)pb_back_buffer();
        need(cur && cur==back && pitch==2560,17);
        uint32_t address=phys(back);
        if(i<3){
            for(unsigned j=0;j<i;++j)need(physical_ring[j]!=address,18);
            physical_ring[i]=address;++xbox_present_receipt[6];
        }else need(physical_ring[i%3]==address,19);
        xbox_present_receipt[3]+=verify(cur,pitch,i,20);
        // While writing another verified distinct buffer, still show the
        // preceding generation. The last one has already been seen on CRT
        // and no newer flip has yet been enqueued: no ABA ambiguity.
        if(i){
            need(last_address!=address && previous!=back && scan_addr()==last_address,30);
            xbox_present_receipt[5]+=verify(previous,pitch,i-1,31);
            need(scan_addr()==last_address,34);
        }
        need(xbox_NvPresent(),40);++xbox_present_receipt[1];
        uint32_t enqueued_after=pb_get_vbl_counter();
        await_selected(address,enqueued_after);
        const uint32_t *shown=xbox_NvReadPresented(&pitch);
        need(shown==back && phys(shown)==scan_addr(),41);
        xbox_present_receipt[4]+=verify(shown,pitch,i,42);
        need(scan_addr()==address,45);
        ++xbox_present_receipt[2];last_address=address;previous=back;
    }
    need(xbox_present_receipt[3]==N*304 && xbox_present_receipt[4]==N*304 &&
         xbox_present_receipt[5]==(N-1)*304 && xbox_present_receipt[6]==3,48);
#if defined(RS3D_NV2A_PRESENT_CREDIT)
    XboxNvPaceReceipt r=xbox_NvPaceReceipt();
    xbox_present_receipt[9]=r.waits;xbox_present_receipt[10]=r.credits;
    xbox_present_receipt[11]=r.queued;xbox_present_receipt[12]=r.tracking;
    need(r.credits>0 && r.waits>=3 && r.waits+r.credits==N && r.queued==N && r.tracking,50);
#endif
    need(xbox_NvShutdown(),60);
    xbox_present_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
