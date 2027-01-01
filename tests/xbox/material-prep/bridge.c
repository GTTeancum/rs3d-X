#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "xbox/bgfx_texture.h"
#include "xbox/material_palette.h"
#include "bridge.h"
#define JOIN_(a,b) a##b
#define JOIN(a,b) JOIN_(a,b)
#define modern_TexRotatePalette JOIN(MATERIAL_PREP_FN,_rotate)
#include "prep.inc"
void MATERIAL_PREP_FN(const SampleMaterial *s)
{
    size_t size=sizeof(ModernTex);
#if defined(RS3D_NV2A_PALETTE_STORAGE)
    size+=(unsigned)s->pal_count*3;
#endif
    ModernTex *t=calloc(1,size);if(!t)abort();
    t->w=s->width;t->h=s->height;t->srcW=s->src_width;t->srcH=s->src_height;
    t->palCount=s->pal_count;t->flags=s->flags;t->paletted=s->paletted;t->mips=s->mips;
    t->byteSize=s->byte_size;t->texels=s->texels;t->handle=17;
    if(t->palCount)memcpy(t->palette,s->palette,(unsigned)t->palCount*3);
    if(s->rotate&&t->palCount){
        s_tex[0]=t;
        if(!modern_TexRotatePalette(0,1,4,(s8)s->rotate))abort();
        s_tex[0]=NULL;
    }
    uint8_t save[768];if(t->palCount)memcpy(save,t->palette,(unsigned)t->palCount*3);
    Upload(t);
    if(t->palCount&&memcmp(t->palette,save,(unsigned)t->palCount*3))abort();
    free(t);
}
