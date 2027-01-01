// Byte-compare real material preparation paths; synthetic CPU inputs only.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "xbox/material_palette.h"
#include "bridge.h"
void prep_00(const SampleMaterial*);void prep_10(const SampleMaterial*);
void prep_01(const SampleMaterial*);void prep_11(const SampleMaterial*);
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);exit(1);}}while(0)
enum{SIDE=32,BYTES=4*SIDE*SIDE};
typedef struct Level{uint8_t mip;uint16_t w,h;uint32_t size;uint8_t p[BYTES];}Level;
typedef struct Capture{unsigned n;Level levels[9];}Capture;
static Capture cap,reference;
static unsigned allocations,released,borrowed;static const uint8_t *expected_src;
static void emit(uint16_t handle,uint8_t mip,uint16_t w,uint16_t h,const uint8_t *src,uint32_t size)
{
    CHECK(handle==17&&cap.n<9&&src&&size==(uint32_t)w*h*4&&size<=BYTES);
    Level *l=&cap.levels[cap.n++];l->mip=mip;l->w=w;l->h=h;l->size=size;memcpy(l->p,src,size);
}
const bgfx_memory_t *bgfx_alloc(uint32_t size)
{
    bgfx_memory_t *m=malloc(sizeof *m+size);CHECK(m);m->size=size;m->data=(uint8_t*)(m+1);allocations++;return m;
}
void bgfx_update_texture_2d(bgfx_texture_handle_t h,uint16_t layer,uint8_t mip,uint16_t x,uint16_t y,
                            uint16_t w,uint16_t ht,const bgfx_memory_t *m,uint16_t pitch)
{
    CHECK(!layer&&!x&&!y&&pitch==UINT16_MAX&&m);emit(h.idx,mip,w,ht,m->data,m->size);
    free((void*)m);released++;
}
void xbox_BgfxUploadBorrowedRGBA8(uint16_t h,uint16_t w,uint16_t ht,const uint8_t *src,uint32_t size)
{
    CHECK(src==expected_src&&!borrowed);borrowed++;emit(h,0,w,ht,src,size);
}
static uint32_t seed=1234567;
static uint32_t rand32(void){seed=seed*1664525u+1013904223u;return seed;}
static unsigned guarded_tables(void)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);CHECK(page>=1024);
    uint8_t *base=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(base!=MAP_FAILED&&!mprotect(base+page,page,PROT_NONE));
    unsigned count=0;
    for(unsigned n=16;n<=256;n*=16)for(unsigned slack=0;slack<8;slack++){
        uint8_t *p=base+page-3*n-slack;uint32_t table[258];
        for(unsigned i=0;i<3*n;i++)p[i]=rand32()>>24;
        CHECK(!mprotect(base,page,PROT_READ));table[0]=table[257]=0xfedcba98;
        xbox_MaterialPalette(table+1,p,n);
        for(unsigned j=0;j<256;j++){
            const uint8_t *v=p+3*(j<n?j:0u);
            CHECK(table[j+1]==((uint32_t)v[0]|(uint32_t)v[1]<<8|(uint32_t)v[2]<<16|0xff000000u));
            count++;
        }
        CHECK(table[0]==0xfedcba98&&table[257]==0xfedcba98&&!mprotect(base,page,PROT_READ|PROT_WRITE));
    }
    CHECK(!munmap(base,2*page));return count;
}
static unsigned guarded_input_rows(void)
{
    const Prepare prep[]={prep_00,prep_10,prep_01,prep_11};
    size_t page=(size_t)sysconf(_SC_PAGESIZE);CHECK(page>=1024);
    uint8_t *base=mmap(NULL,page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(base!=MAP_FAILED&&!mprotect(base+page,page,PROT_NONE));
    uint8_t *src=base+page-16*16*4;
    for(unsigned i=0;i<16*16*4;i++)src[i]=(uint8_t)(rand32()>>24);
    CHECK(!mprotect(base,page,PROT_READ));
    unsigned checked=0;
    for(unsigned key=0;key<2;key++)for(unsigned mips=0;mips<2;mips++){
        SampleMaterial s={16,16,13,15,0,key?HALTEXF_COLOURKEY:HALTEXF_ALPHA,0,mips,16*16*4,src,NULL,0};
        for(unsigned op=0;op<4;op++){
            memset(&cap,0,sizeof cap);allocations=released=borrowed=0;expected_src=src;
            prep[op](&s);
            if(!op)reference=cap;else CHECK(!memcmp(&cap,&reference,sizeof cap));
            checked++;
        }
    }
    CHECK(!munmap(base,page*2));return checked;
}
int main(void)
{
    const Prepare prep[]={prep_00,prep_10,prep_01,prep_11};
    const unsigned dims[][2]={{1,1},{1,16},{16,1},{8,4},{16,16},{32,8},{8,32}};
    uint8_t pixels[BYTES+8],backup[sizeof pixels],pal[3*256],pal_copy[sizeof pal];
    unsigned cases=0,levels=0,avoided=0,bytes_avoided=0;
    for(unsigned d=0;d<sizeof dims/sizeof dims[0];d++)for(unsigned type=0;type<9;type++)
    for(unsigned mips=0;mips<2;mips++)for(unsigned variant=0;variant<3;variant++){
        unsigned w=dims[d][0],h=dims[d][1];
        for(unsigned i=0;i<sizeof pixels;i++)pixels[i]=(uint8_t)(rand32()>>24);
        for(unsigned i=0;i<sizeof pal;i++)pal[i]=(uint8_t)(rand32()>>24);
        bool indexed=type==3||type==4||type==5||type==8;
        uint16_t count=type==3?16:type==4?256:type==5?19:type==6?256:type==8?16:0;
        uint16_t flags=type==1?HALTEXF_ALPHA:type==2||type==6||type==8?HALTEXF_COLOURKEY:0;
        uint8_t *src=pixels+variant;
        for(unsigned i=0;i<w*h;i++){
            if(indexed)src[i]=(uint8_t)(i%4==0?255:i%3==0?16:i*17+variant);
            else src[4*i+3]=(uint8_t)((i+variant)%3==0?0:(i+variant)%3==1?255:37);
        }
        // Keyed+paletted is not produced by native creation either; ensure
        // unknown combinations remain exactly as in the source.
        uint32_t size=w*h*(indexed?1:4);
        SampleMaterial s={w,h,w>1&&variant?w-1:w,h>1&&variant?h-1:h,count,flags,indexed,mips,
                          type==7?size-1:size,src,pal,variant==1?-1:variant==2?1:0};
        memcpy(backup,pixels,sizeof pixels);memcpy(pal_copy,pal,sizeof pal);
        unsigned expected_avoided=!indexed&&!(flags&HALTEXF_COLOURKEY)&&!mips&&s.byte_size==w*h*4;
        unsigned ref_allocs=0;
        for(unsigned op=0;op<4;op++){
            memset(&cap,0,sizeof cap);allocations=released=borrowed=0;expected_src=src;
            prep[op](&s);
            CHECK(allocations==released&&cap.n&&cap.n==allocations+borrowed&&!memcmp(pixels,backup,sizeof pixels)&&!memcmp(pal,pal_copy,sizeof pal));
            if(!op){reference=cap;ref_allocs=allocations;levels+=cap.n;}
            else CHECK(!memcmp(&cap,&reference,sizeof cap));
            unsigned borrows=(op==1||op==3)?expected_avoided:0;
            CHECK(borrowed==borrows&&allocations+borrows==ref_allocs);
        }
        avoided+=expected_avoided;bytes_avoided+=expected_avoided*w*h*4;cases++;
    }
    printf("%u materials/%u uploaded levels x four toggles byte-exact; %u plain alloc/copy/free paths (%u bytes) avoided; %u guarded lookup entries exact; %u read-only page-end RGBA/key/mip cases\n",
           cases,levels,avoided,bytes_avoided,guarded_tables(),guarded_input_rows());
}
