// Synthetic ownership / delayed-consumer test. No original game bytes,
// timings, rendering, or emulation results are inferred from this fixture.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xbox/nv2a_draw.h"
#include "xbox/render_detail.h"
uint64_t xbox_RdetailNow(void){static uint64_t count;return ++count;}
#include "xbox/float_bits.h"
#if defined(RS3D_NV2A_MORTON_UPLOAD)
#include "xbox/morton_upload.h"
#endif
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
enum{skips=1};
#else
enum{skips=0};
#endif
enum{PAGE_READWRITE=4,PAGE_WRITECOMBINE=0x400,VERTICES_PER_DRAW=4095,
     NV2A_ADDRESS_LIMIT=0x03ffb000,WORDS=256,GUARD=8};
enum{CANARY=0x789abcdeu};
#define CHECK(e) do{if(!(e)){fprintf(stderr,"line %d: %s\n",__LINE__,#e);exit(1);}}while(0)
static const uint32_t palette[]={0xff112233u,0xff445566u,0xff778899u,0xffabcdefu};
static struct {uint32_t data[GUARD+WORDS+GUARD];uint32_t size;bool live;} pages[8];
static struct {const uint32_t *word;uint32_t sample;} fifo[32];
static bool initialized=true,frame_open=true,deny_next;
typedef uint32_t NativeVertex; // reservation only; the mock doesn't render vertices
static NativeVertex vertices_gpu[32];
static unsigned vertex_capacity=32;
static unsigned queued,retired,sampled,freed,checks,expected_fresh,uploads,vertex_used;
static void mock_submit(const XboxNvTexture *t)
{
    if(!t)return;
    CHECK(t->memory&&queued<32);
    fifo[queued].word=t->memory;fifo[queued].sample=*fifo[queued].word;queued++;
}
static int pb_busy(void){return 0;}
static void pb_wait_until_gr_not_busy(void)
{
    for(unsigned i=0;i<queued;i++,sampled++)CHECK(*fifo[i].word==fifo[i].sample);
    queued=0;retired++;
}
static void *MmAllocateContiguousMemoryEx(uint32_t n,unsigned lo,unsigned hi,unsigned align,unsigned fl)
{
    CHECK(!lo&&hi==NV2A_ADDRESS_LIMIT&&!align&&fl==(PAGE_READWRITE|PAGE_WRITECOMBINE)&&n&&n<=WORDS*4&&n%4==0);
    if(deny_next){deny_next=false;return NULL;}
    for(unsigned i=0;i<8;i++)if(!pages[i].live){
        pages[i].live=true;pages[i].size=n/4;
        for(unsigned j=0;j<GUARD+WORDS+GUARD;j++)pages[i].data[j]=CANARY;
        return pages[i].data+GUARD;
    }
    return NULL;
}
static void MmFreeContiguousMemory(void *ptr)
{
    CHECK(!queued);
    for(unsigned i=0;i<8;i++)if(ptr==pages[i].data+GUARD){
        CHECK(pages[i].live);pages[i].live=false;freed++;
        for(unsigned j=0;j<GUARD+WORDS+GUARD;j++)
            if(j<GUARD||j>=GUARD+pages[i].size)CHECK(pages[i].data[j]==CANARY);
        return;
    }
    CHECK(false);
}
#include "fresh_source.inc"
static void upd(XboxNvTexture *t,unsigned index,bool eligible)
{
    uint8_t src[4*4*4];
    for(unsigned i=0;i<16;i++){
        src[i*4]=palette[index]>>16;src[i*4+1]=palette[index]>>8;
        src[i*4+2]=palette[index];src[i*4+3]=palette[index]>>24;
    }
    unsigned before=retired,vbefore=vertex_used;
    CHECK(xbox_NvTextureUpdate(t,0,0,4,4,src,16));
    CHECK(retired-before==(unsigned)!(eligible&&skips));
    CHECK(vertex_used==((eligible&&skips)?vbefore:0));
    for(unsigned y=0;y<4;y++)for(unsigned x=0;x<4;x++){
        unsigned word=t->swizzled?swizzled_index(x,y,t->width,t->height):y*t->pitch/4+x;
        CHECK(((uint32_t*)t->memory)[word]==palette[index]);
    }
    checks++;uploads++;expected_fresh+=eligible;
}
static void draw(const XboxNvTexture *t,bool ok)
{
    const D3DTLVERTEX q[3]={{.rhw=1},{.rhw=1},{.rhw=1}};
    XboxNvState s={.color=t?XBOX_NV_TEXTURE:XBOX_NV_VERTEX,.alpha=XBOX_NV_VERTEX,
        .clamp_u=true,.clamp_v=true,.scissor={0,0,32,32}};
    unsigned before=queued,fence=retired;
    CHECK(xbox_NvDrawTL(q,ok?3u:2u,&s,t)==ok);
    CHECK(queued==(fence==retired?before:0u)+(ok&&t?1u:0u));
    checks++;
}
static void create(XboxNvTexture *t,bool padded)
{
    unsigned before=retired;CHECK(xbox_NvTextureCreate(t,padded?5:4,4,NULL,0));
    CHECK(retired==before&&t->swizzled==!padded);checks++;
}
static void destroy(XboxNvTexture *t)
{
    unsigned before=retired,fbefore=freed;xbox_NvTextureDestroy(t);
    CHECK(retired==before+1&&freed==fbefore+1&&t->memory==NULL);checks++;
}
int main(void)
{
    XboxNvTexture a={0},b={0},c={0},d={0};uint8_t zeros[64]={0};
    draw(NULL,true);create(&a,false);
    CHECK(!xbox_NvTextureUpdate(&a,4,0,1,1,zeros,4));
    CHECK(!xbox_NvTextureUpdate(&a,0,0,1,1,zeros,3));
    CHECK(!xbox_NvTextureUpdate(&a,0,0,1,4,zeros,UINT32_MAX));
    CHECK(!xbox_NvTextureUpdate(&a,0,0,0,1,zeros,4));
    CHECK(!xbox_NvTextureUpdate(&a,0,0,1,1,NULL,4));
    CHECK(!xbox_NvTextureCreate(&a,4,4,NULL,0)); // no nested ownership
    draw(&a,false);upd(&a,0,true);upd(&a,1,false);
    draw(&a,true);
    // Fresh inline initialization must not drain an unrelated live draw.
    unsigned before=retired,vbefore=vertex_used;
    CHECK(xbox_NvTextureCreate(&b,4,4,zeros,16));
    CHECK(retired-before==1u-skips&&vertex_used==(skips?vbefore:0u));
    uploads++;expected_fresh++;draw(&b,true);
    upd(&a,2,false);draw(&a,true);upd(&b,3,false);draw(&b,true);
    create(&c,true); // test independently pitched linear backing
    XboxNvTexture alias=c;alias.memory=(uint8_t*)c.memory+4;
    draw(&alias,true);upd(&c,3,false);draw(&c,true);
    create(&d,false);XboxNvTexture shallow=d;
    upd(&shallow,1,false);upd(&d,2,false);
    destroy(&c);destroy(&d);
    create(&c,true);draw(NULL,true);upd(&c,0,false);
    destroy(&c);create(&c,false);create(&d,true);
    upd(&c,1,false);upd(&d,2,false);destroy(&c);destroy(&d);
    create(&d,true);finish_gpu();upd(&d,3,false);destroy(&d);
    create(&c,false);deny_next=true;
    CHECK(!xbox_NvTextureCreate(&d,4,4,NULL,0));CHECK(!d.memory);
    upd(&c,1,true); // failed allocator did not submit or alias a texture
    draw(&c,true);void *last=c.memory;destroy(&c);
    create(&d,false);CHECK(d.memory==last); // allocator deliberately reuses addresses
    alias=d;upd(&alias,0,false);upd(&d,2,false);draw(&d,true);
    destroy(&d);destroy(&a);destroy(&b);
    // First writes that are partial or have an altered descriptor must not bypass.
    create(&a,true);upd(&a,3,false);destroy(&a); // width 4 of 5
    create(&a,false);a.pitch+=4;upd(&a,2,false);a.pitch-=4;upd(&a,3,false);destroy(&a);
    // The complete first fill of a padded linear surface is eligible.
    create(&a,true);uint8_t padded[5*4*4];
    for(unsigned i=0;i<sizeof padded;i++)padded[i]=0x7e;
    before=retired;CHECK(xbox_NvTextureUpdate(&a,0,0,5,4,padded,20));
    CHECK(retired-before==1u-skips);
    for(unsigned y=0;y<4;y++)for(unsigned x=0;x<a.pitch/4;x++)
        CHECK(((uint32_t*)a.memory)[y*a.pitch/4+x]==(x<5?0x7e7e7e7eu:0));
    uploads++;expected_fresh++;destroy(&a);
    // If the first fill did not drain a busy arena, real DrawTL must still
    // fence at wrap. A skipped upload fence is not always a net saved stall.
    finish_gpu();vertex_capacity=5;draw(NULL,true);CHECK(vertex_used==3);
    create(&a,false);upd(&a,0,true);before=retired;draw(&a,true);
    CHECK(retired-before==skips&&vertex_used==3);destroy(&a);
    CHECK(!live_textures&&!queued&&sampled>0&&freed>0);
    XboxRenderDetail rd=xbox_RdetailTake();
    CHECK(rd.swizzled+rd.linear==uploads&&rd.created==freed&&rd.destroyed==freed&&!rd.live_bytes&&!rd.live_n);
#if defined(RS3D_NV2A_FRESH_TEXTURE_UPLOAD)
    CHECK(rd.fresh_uploads==expected_fresh&&rd.fenced_uploads==uploads-expected_fresh);
    rd=xbox_RdetailTake();CHECK(!rd.fresh_uploads&&!rd.fenced_uploads);
#endif
    printf("fresh=%d: %u checks; %u uploads (%u eligible), %u retirements, %u delayed samples, %u guarded frees\n",
           skips,checks,uploads,expected_fresh,retired,sampled,freed);
    return 0;
}
