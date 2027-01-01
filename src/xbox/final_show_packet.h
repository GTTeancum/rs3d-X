// Include after the pinned pbkit push-buffer/method declarations. Four ordinary
// incrementing packets (21 dwords); preserve pbkit's header/count/debug checks.
#pragma once
#include "xbox/final_show_blit.h"
static inline uint32_t *xbox_FinalBlitPacket(uint32_t *p,uint32_t src)
{
    pb_push_to(SUBCH_4,p++,NV10_CONTEXT_SURFACES_2D_SET_DMA_IN_MEMORY0,2);
    *p++=DMA_CHANNEL_3D_3;*p++=DMA_CHANNEL_BITBLT_IMAGES;
    pb_push_to(SUBCH_4,p++,NV10_CONTEXT_SURFACES_2D_FORMAT,4);
    *p++=XBOX_SHOW_FMT2D;
    *p++=(XBOX_SHOW_PITCH<<16)|XBOX_SHOW_PITCH;
    *p++=src;*p++=0; // DMA3 starts at zero; DMA11 already starts at this back.
    pb_push_to(SUBCH_3,p++,NV_IMAGE_BLIT_COLOR_KEY,7);
    for(unsigned i=0;i<6;++i)*p++=XBOX_SHOW_NULL; // key,clip,pattern,ROP,beta1,beta4
    *p++=XBOX_SHOW_SURF2D;
    pb_push_to(SUBCH_3,p++,NV_IMAGE_BLIT_OPERATION,4);
    *p++=3;*p++=0;*p++=0;*p++=(XBOX_SHOW_H<<16)|XBOX_SHOW_W; // SRCCOPY; no conversion
    return p;
}
