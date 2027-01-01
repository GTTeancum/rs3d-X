#pragma once
#include <stdint.h>
typedef struct SampleMaterial {
    uint16_t width,height,src_width,src_height,pal_count,flags;
    uint8_t paletted,mips;
    uint32_t byte_size;
    uint8_t *texels,*palette;int rotate;
} SampleMaterial;
typedef void (*Prepare)(const SampleMaterial*);
