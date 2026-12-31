// Synthetic page-map refusals and actual NXDK contiguous vertex allocation
// checks. No title data; the host variant intentionally has no native probes.
#include "xbox/vertex_arena_dma.h"
#if defined(RS3D_HOST_ORACLE)
#include <stdio.h>
#else
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#endif

enum { BUS_LIMIT=0x03ffb000 };
static uint32_t failure,rows,layouts,refusals,edge_cases,fake_probes,device_probes;
static uint32_t device_rows,device_layouts,device_only_calls;
static uintptr_t virtual_base,broken;
static uint32_t bus_base;
volatile uint32_t rs3d_vertex_bus_receipt[16];
#define CHECK(x) do{if(!(x)&&!failure)failure=__LINE__;}while(0)
static uint32_t model(const void *p)
{
    ++fake_probes;
    return (bus_base+(uint32_t)((uintptr_t)p-virtual_base))^((uintptr_t)p==broken?0x1000u:0);
}
static void rejects(const XboxVertexDmaWindow *w,uintptr_t p)
{
    uint32_t guard=0xb68a12;
    CHECK(!xbox_VertexDmaAddress(w,(const void *)p,&guard)&&guard==0xb68a12);
    ++refusals;
}
static const unsigned attr[2][4]={{0,16,36,20},{0,16,48,32}};
#if !defined(RS3D_HOST_ORACLE)
static uint32_t kernel_lookup(const void *p)
{
    ++device_probes;
    return (uint32_t)MmGetPhysicalAddress((void *)p);
}
#endif
static void synthetic(void)
{
    static const unsigned offs[]={0,1,17,255,2048,4094,4095};
    static const uint32_t cap[]={4095,16380};
    static const unsigned stride[]={40,64};
    XboxVertexDmaWindow w={0};uint32_t out=0;
    for(unsigned o=0;o<sizeof offs/sizeof *offs;o++)
      for(unsigned c=0;c<2;c++)for(unsigned fmt=0;fmt<2;fmt++){
        virtual_base=(uintptr_t)0x80100000+offs[o];bus_base=0x106000+offs[o];broken=0;
        uint32_t bytes=cap[c]*stride[fmt];
        CHECK(xbox_VertexDmaOpen(&w,(const void *)virtual_base,bytes,BUS_LIMIT,model));
        const uint32_t old=fake_probes;
        for(uint32_t i=0;i<cap[c];i++)for(unsigned a=0;a<4;a++){
            uint32_t d=i*stride[fmt]+attr[fmt][a];
            CHECK(xbox_VertexDmaAddress(&w,(const void *)(virtual_base+d),&out));
            CHECK(out==bus_base+d);++rows;
        }
        CHECK(fake_probes==old);++layouts;
        CHECK(xbox_VertexDmaAddress(&w,(const void *)(virtual_base+bytes-1),&out)&&out==bus_base+bytes-1);
        rejects(&w,virtual_base-1);rejects(&w,virtual_base+bytes);rejects(&w,0);
        const uintptr_t last=virtual_base+bytes-1;
        // Challenge EVERY internal page, including middle pages that an
        // endpoint-only check would miss. Any rejection must revoke prior use.
        for(uintptr_t k=(virtual_base&~(uintptr_t)4095)+4096;k<last;k+=4096){
            broken=k;CHECK(!xbox_VertexDmaOpen(&w,(const void *)virtual_base,bytes,BUS_LIMIT,model));
            rejects(&w,virtual_base);++edge_cases;
        }
        broken=last;CHECK(!xbox_VertexDmaOpen(&w,(const void *)virtual_base,bytes,BUS_LIMIT,model));
        rejects(&w,last);++edge_cases;
      }
    virtual_base=0x200;bus_base=0;broken=0;
    CHECK(xbox_VertexDmaOpen(&w,(void *)virtual_base,1,0,model));
    CHECK(xbox_VertexDmaAddress(&w,(void *)virtual_base,&out)&&out==0);
    CHECK(!xbox_VertexDmaAddress(&w,(void *)virtual_base,0));
    CHECK(!xbox_VertexDmaAddress(0,(void *)virtual_base,&out));
    CHECK(!xbox_VertexDmaOpen(&w,(void *)virtual_base,0,BUS_LIMIT,model));rejects(&w,virtual_base);
    CHECK(!xbox_VertexDmaOpen(&w,(void *)virtual_base,1,1,0));rejects(&w,virtual_base);
    CHECK(!xbox_VertexDmaOpen(&w,0,1,BUS_LIMIT,model));rejects(&w,virtual_base);
    CHECK(!xbox_VertexDmaOpen(0,(void *)virtual_base,2,BUS_LIMIT,model));
    virtual_base=UINTPTR_MAX-7;bus_base=UINT32_MAX-7;
    CHECK(xbox_VertexDmaOpen(&w,(void *)virtual_base,8,UINT32_MAX,model));
    CHECK(xbox_VertexDmaAddress(&w,(const void *)UINTPTR_MAX,&out)&&out==UINT32_MAX);
    rejects(&w,virtual_base-1);rejects(&w,0);
    CHECK(!xbox_VertexDmaOpen(&w,(void *)virtual_base,9,UINT32_MAX,model));rejects(&w,virtual_base);
    virtual_base=4096;bus_base=BUS_LIMIT-5;
    CHECK(xbox_VertexDmaOpen(&w,(void *)virtual_base,6,BUS_LIMIT,model));
    CHECK(!xbox_VertexDmaOpen(&w,(void *)virtual_base,7,BUS_LIMIT,model));rejects(&w,virtual_base);
    bus_base=BUS_LIMIT+1;CHECK(!xbox_VertexDmaOpen(&w,(void *)virtual_base,1,BUS_LIMIT,model));
    rejects(&w,virtual_base);
}
#if !defined(RS3D_HOST_ORACLE)
static void native(void)
{
  _Static_assert(PAGE_SIZE==XBOX_ARENA_PAGE,"Xbox page size");
  for(unsigned cap=4095;cap<=16380;cap*=4)for(unsigned fmt=0;fmt<2;fmt++){
    unsigned stride=fmt?64:40,bytes=cap*stride;
    unsigned char *a=MmAllocateContiguousMemoryEx(bytes,0,BUS_LIMIT,0,PAGE_READWRITE|PAGE_WRITECOMBINE);
    CHECK(a!=0);if(!a)return;
    XboxVertexDmaWindow w;
    if(!xbox_VertexDmaOpen(&w,a,bytes,BUS_LIMIT,kernel_lookup)){
        CHECK(false);MmFreeContiguousMemory(a);return;
    }
    uint32_t probes=device_probes, out=0;
    for(uint32_t i=0;i<cap;i++)for(unsigned j=0;j<4;j++){
        const void *p=a+i*stride+attr[fmt][j];
        CHECK(xbox_VertexDmaAddress(&w,p,&out));CHECK(out==kernel_lookup(p));++device_rows;
    }
    CHECK(device_probes-probes==4*cap);device_only_calls+=4*cap;
    w=(XboxVertexDmaWindow){0};rejects(&w,(uintptr_t)a);
    MmFreeContiguousMemory(a);++device_layouts;
  }
}
#endif
int main(void)
{
    synthetic();
#if !defined(RS3D_HOST_ORACLE)
    native();
#endif
    rs3d_vertex_bus_receipt[1]=failure?2:1;rs3d_vertex_bus_receipt[2]=failure;
    rs3d_vertex_bus_receipt[3]=layouts;rs3d_vertex_bus_receipt[4]=rows;rs3d_vertex_bus_receipt[5]=edge_cases;
    rs3d_vertex_bus_receipt[6]=refusals;rs3d_vertex_bus_receipt[7]=fake_probes;
    rs3d_vertex_bus_receipt[8]=device_layouts;rs3d_vertex_bus_receipt[9]=device_rows;
    rs3d_vertex_bus_receipt[10]=device_probes-device_only_calls;rs3d_vertex_bus_receipt[11]=device_only_calls;
    __asm__ volatile("" ::: "memory");rs3d_vertex_bus_receipt[0]=0x52534255;
#if defined(RS3D_HOST_ORACLE)
    for(unsigned i=0;i<16;i++)printf("%u%c",(unsigned)rs3d_vertex_bus_receipt[i],i==15?'\n':' ');
    return failure?1:0;
#else
    for(;;)Sleep(1000);
#endif
}
