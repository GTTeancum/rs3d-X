// Native, donor-free comparison. A receipt saying "submitted" does not pass:
// every displayed word must match after the actual PCRTC selects this buffer.
#include <windows.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/nv2a_draw.h"
#include "xbox/final_show_blit.h"
enum { W=XBOX_SHOW_W,H=XBOX_SHOW_H,P=W*H,GEN=6,N=2*GEN };
static uint8_t rgba[P*4];
static XboxNvTexture uploaded;
volatile uint32_t xbox_present_blit_dirty[2]; // complete decoy pixels; unread GPU rewrites
volatile uint32_t xbox_present_blit_receipt[16];
volatile uint32_t xbox_present_blit_failure[8]; // generation, pass, step, index, actual, want, pitch, VBL
static void need(bool pass,uint32_t code)
{
    if(pass)return;
    xbox_present_blit_failure[2]=code;
    xbox_present_blit_failure[7]=pb_get_vbl_counter();
    xbox_present_blit_receipt[14]=code;xbox_present_blit_receipt[15]=0x4641494c;
    for(;;)Sleep(1000);
}
static uint32_t pattern(unsigned x,unsigned y,unsigned g)
{
    // Odd per-channel X strides give every value of every channel on every row,
    // including exact zero/255 alpha. Rows, corners, texture/tile edges and all
    // six generations have distinct independent color/alpha relationships.
    unsigned r=(x+3*y+17*g)&255u;
    unsigned v=(9*x+5*y+41*g+29)&255u;
    unsigned b=((x*37)^(y*19)^(g*73)^0x5du)&255u;
    unsigned a=(7*x+11*y+67*g+0x31u)&255u;
    return a<<24|r<<16|v<<8|b;
}
static void build_input(unsigned g)
{
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        uint32_t c=pattern(x,y,g);uint8_t *p=rgba+4*(y*W+x);
        p[0]=c>>16;p[1]=c>>8;p[2]=c;p[3]=c>>24;
    }
    need(xbox_NvTextureUpdate(&uploaded,0,0,W,H,rgba,XBOX_SHOW_PITCH),10);
}
static const XboxNvState textured={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_TEXTURE,
    .rgba_write_mask=15,.clamp_u=true,.clamp_v=true,.scissor={0,0,W,H}};
static const D3DTLVERTEX quad[6]={
    {0,0,0,1,0xffffffff,0,0,0},{W,0,0,1,0xffffffff,0,1,0},
    {0,H,0,1,0xffffffff,0,0,1},{W,0,0,1,0xffffffff,0,1,0},
    {W,H,0,1,0xffffffff,0,1,1},{0,H,0,1,0xffffffff,0,0,1}
};
static bool final_copy(unsigned picture)
{
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    return xbox_NvCopyForFinalShow(picture);
#else
    return xbox_NvCopyPictureToBack(picture);
#endif
}
static uint32_t scan_addr(void){return VIDEOREG(0x00600800u)&0x03ffffffu;}
static uint32_t bus(const void *p){return (uint32_t)MmGetPhysicalAddress((void*)p);}
static void await_selected(uint32_t address,uint32_t after)
{
    for(unsigned i=0;i<32;++i){
        uint32_t a=pb_get_vbl_counter(),crt=scan_addr(),b=pb_get_vbl_counter();
        if(a==b && a!=after && (uint32_t)(a-after)<0x80000000u && crt==address)return;
        pb_wait_for_vbl();
    }
    need(false,70);
}
static unsigned verify(const void *ptr,uint32_t pitch,unsigned g,unsigned code)
{
    need(ptr && pitch==XBOX_SHOW_PITCH,code);
    const volatile uint32_t *p=(const volatile uint32_t*)ptr;
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        unsigned i=y*W+x;uint32_t got=p[i],want=pattern(x,y,g);
        if(got!=want){
            xbox_present_blit_failure[3]=i;xbox_present_blit_failure[4]=got;
            xbox_present_blit_failure[5]=want;xbox_present_blit_failure[6]=pitch;
            need(false,code+1);
        }
    }
    return P;
}
int main(void)
{
    uint32_t physical_ring[3]={0},last_address=0,pitch=0;
    const uint32_t *last_back=0;
    xbox_present_blit_receipt[0]=0x50424c54;
    need(xbox_NvInitPictures(),1);
    need(xbox_NvTextureCreate(&uploaded,W,H,0,0),2);
    need(!final_copy(0),3); // no open transaction
    for(unsigned g=0;g<GEN;++g){
        const unsigned pic=g&1;
        xbox_present_blit_failure[0]=g;xbox_present_blit_failure[1]=0;
        build_input(g);
        need(xbox_NvBeginPicture(pic,true,0x32883513),11);
        need(!final_copy(pic),12); // illegal destination; no queue advancement
        need(xbox_NvDrawTL(quad,6,&textured,&uploaded),13);
        need(xbox_NvEndExtra(),14);
        const uint32_t *picture=xbox_NvReadPicture(pic,&pitch);
        need(picture==(const uint32_t*)(const void*)pb_extra_buffer(pic),15);
        xbox_present_blit_receipt[6]+=verify(picture,pitch,g,20); // independent source, then repeated below
        for(unsigned pass=0;pass<2;++pass){
            unsigned i=2*g+pass; xbox_present_blit_failure[1]=pass;
            if(pass && (g==2 || g==5)){
                // The old quad above verified this exact pattern. Now make a *different*
                // image CPU-visible in the same underlying guest VRAM, then repaint the
                // expected pattern by GPU only. No source read, texture sampling or
                // readback between this rewrite and the tested final display transfer.
                // A 2D implementation that uses stale guest RAM instead of the most
                // recent GPU-rendered surface must fail, even after the old-quad proof.
                const uint32_t decoy=0xffde9173u^(g*0x3549u);
                need(xbox_NvBeginPicture(pic,true,decoy) && xbox_NvEndExtra(),60);
                const volatile uint32_t *old=xbox_NvReadPicture(pic,&pitch);
                need(old && pitch==XBOX_SHOW_PITCH,61);
                for(unsigned z=0;z<P;++z){
                    uint32_t observed=old[z];
                    if(observed!=decoy){
                        xbox_present_blit_failure[3]=z;xbox_present_blit_failure[4]=observed;
                        xbox_present_blit_failure[5]=decoy;xbox_present_blit_failure[6]=pitch;
                        need(false,62);
                    }
                }
                xbox_present_blit_dirty[0]+=P;
                need(xbox_NvBeginPicture(pic,false,0) && xbox_NvDrawTL(quad,6,&textured,&uploaded) &&
                     xbox_NvEndExtra(),63);
                ++xbox_present_blit_dirty[1];
            }
            bool generic=pass && g==1;
            need(generic?xbox_NvBegin(0xc52f6311u):xbox_NvBeginDisplay(),23);
            need(!final_copy(2),24); // out of range; a valid new operation remains possible
            if(pass && g==4){
                // A real accepted earlier draw, then a genuine readback which resets vertex_used.
                // This must remain a legacy quad, not a freshly owned display begin.
                const XboxNvState state={.color=XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,.scissor={0,0,W,H}};
                need(xbox_NvDrawTL(quad,3,&state,0),25);
                need(xbox_NvReadBack(&pitch)!=0 && pitch==XBOX_SHOW_PITCH,26);
            }
            // Same independent, unmodified picture per pair. Pass zero ALWAYS
            // uses the actual old quad, even in the candidate executable.
            need(pass?final_copy(pic):xbox_NvCopyPictureToBack(pic),27);
            const uint32_t *cur=xbox_NvReadBack(&pitch);
            uint32_t *back=(uint32_t*)(void*)pb_back_buffer();
            need(cur && cur==back && cur!=picture,28);uint32_t addr=bus(back);
            if(i<3){
                for(unsigned j=0;j<i;++j)need(physical_ring[j]!=addr,29);
                physical_ring[i]=addr;++xbox_present_blit_receipt[10];
            }else need(physical_ring[i%3]==addr,30);
            xbox_present_blit_receipt[2+pass]+=verify(cur,pitch,g,31);
            // Use SDK-owned lifetime mappings, never dereference a stale borrowed
            // readback. Extra allocations live for the entire one pb_init/pb_kill.
            xbox_present_blit_receipt[6]+=verify(pb_extra_buffer(pic),pitch,g,33);
            if(g)xbox_present_blit_receipt[8]+=verify(pb_extra_buffer(pic^1),pitch,g-1,35);
            if(i){
                need(last_back!=back && last_address!=addr && scan_addr()==last_address,37);
                xbox_present_blit_receipt[7]+=verify(last_back,pitch,(i-1)/2,38);
                need(scan_addr()==last_address,40);
            }
            need(xbox_NvPresent(),41);++xbox_present_blit_receipt[1];
            uint32_t queued_vbl=pb_get_vbl_counter();await_selected(addr,queued_vbl);
            const uint32_t *shown=xbox_NvReadPresented(&pitch);
            need(shown==back && bus(shown)==scan_addr(),42);
            xbox_present_blit_receipt[4+pass]+=verify(shown,pitch,g,43);
            need(scan_addr()==addr,45);
            last_back=back;last_address=addr;
        }
        // Deliberately sample the *newly written* last destination through the 3D
        // texture path, to a distinct GPU target. It remains selected throughout.
        need(scan_addr()==last_address && pb_extra_buffer(pic^1)!=(void*)last_back,46);
        XboxNvTexture selected={(void*)last_back,W,H,XBOX_SHOW_PITCH,false};
        need(xbox_NvBeginPicture(pic^1,true,0x43f12265),47);
        need(xbox_NvDrawTL(quad,6,&textured,&selected),48);need(xbox_NvEndExtra(),49);
        const uint32_t *echo=xbox_NvReadPicture(pic^1,&pitch);
        xbox_present_blit_receipt[9]+=verify(echo,pitch,g,50);need(scan_addr()==last_address,52);
    }
    need(xbox_present_blit_receipt[1]==N && xbox_present_blit_receipt[2]==GEN*P &&
         xbox_present_blit_receipt[3]==GEN*P && xbox_present_blit_receipt[4]==GEN*P &&
         xbox_present_blit_receipt[5]==GEN*P && xbox_present_blit_receipt[6]==3*GEN*P &&
         xbox_present_blit_receipt[7]==(N-1)*P && xbox_present_blit_receipt[8]==(N-2)*P &&
         xbox_present_blit_receipt[9]==GEN*P && xbox_present_blit_receipt[10]==3,53);
#if defined(RS3D_NV2A_FINAL_SHOW_BLIT)
    XboxNvBlitReceipt b=xbox_NvBlitReceipt();xbox_present_blit_receipt[11]=b.copies;
    xbox_present_blit_receipt[12]=b.fallbacks;need(b.copies==4 && b.fallbacks==2,54);
#endif
    need(xbox_present_blit_dirty[0]==2*P && xbox_present_blit_dirty[1]==2,64);
    xbox_NvTextureDestroy(&uploaded);need(xbox_NvShutdown(),55);
    xbox_present_blit_receipt[13]=GEN;xbox_present_blit_receipt[14]=0;xbox_present_blit_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
