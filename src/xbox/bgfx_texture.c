#if defined(NXDK) && defined(RE_MODERN_RENDERER)
#include "xbox/bgfx_texture.h"
#include "re/hook.h"
#include <stdlib.h>
#include <string.h>

// Same narrow bgfx C texture API used by the upstream S30 backend; no
// desktop bgfx runtime is linked. The original converter supplies RGBA8.
enum { MAX_NATIVE_TEXTURES = 4096 };
static XboxNvTexture textures[MAX_NATIVE_TEXTURES];

static void fail(const char *what)
{
    re_Log("Xbox texture provider: %s", what);
    abort();
}

const XboxNvTexture *xbox_BgfxTexture(uint16_t handle)
{
    return handle < MAX_NATIVE_TEXTURES && textures[handle].memory ?
           &textures[handle] : NULL;
}

#if defined(RS3D_NV2A_NATIVE_INDEX8)
uint16_t xbox_BgfxIndex8Create(uint16_t w,uint16_t h,uint32_t n,uint16_t entries)
{
    for(uint16_t i=0;i<MAX_NATIVE_TEXTURES;++i)if(!textures[i].memory){
        return xbox_NvIndex8Create(&textures[i],w,h,n,entries)?i:UINT16_MAX;
    }
    return UINT16_MAX;
}
bool xbox_BgfxIsIndex8(uint16_t id){
    const XboxNvTexture *t=xbox_BgfxTexture(id);return t&&t->indexed8;
}
void xbox_BgfxIndex8Upload(uint16_t id,const uint8_t *indices,uint32_t n,const uint8_t *palette,uint16_t entries)
{
    if(!xbox_BgfxIsIndex8(id)||!xbox_NvIndex8Update(&textures[id],indices,n,palette,entries))
        fail("invalid original indexed texture upload");
}
#endif

const bgfx_memory_t *bgfx_alloc(uint32_t size)
{
    if (size > SIZE_MAX - sizeof(bgfx_memory_t))
        fail("allocation overflow");
    bgfx_memory_t *m = malloc(sizeof *m + size);
    if (!m)
        fail("upload allocation failed");
    m->data = (uint8_t*)(m + 1);
    m->size = size;
    return m;
}

bgfx_texture_handle_t bgfx_create_texture_2d(uint16_t width, uint16_t height, bool hasMips,
    uint16_t numLayers, bgfx_texture_format_t format, uint64_t flags,
    const bgfx_memory_t *mem, uint64_t external)
{
    bgfx_texture_handle_t result = {UINT16_MAX};
    // Original Direct3D texture path uses only a single RGBA8 level.
    if (!hasMips && numLayers == 1 && format == BGFX_TEXTURE_FORMAT_RGBA8 &&
        !flags && !external && (!mem || (uint64_t)width * height * 4 <= mem->size)) {
        for (uint16_t i = 0; i < MAX_NATIVE_TEXTURES; ++i) {
            if (textures[i].memory)
                continue;
            if (xbox_NvTextureCreate(&textures[i], width, height,
                    mem ? mem->data : NULL, (uint32_t)width * 4))
                result.idx = i;
            break;
        }
    }
    free((void*)mem);
    return result;
}

void bgfx_update_texture_2d(bgfx_texture_handle_t handle, uint16_t layer,
    uint8_t mip, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
    const bgfx_memory_t *mem, uint16_t pitch)
{
    uint32_t row = pitch == UINT16_MAX ? (uint32_t)width * 4 : pitch;
    bool valid = !layer && !mip && mem && width && height &&
        row >= (uint32_t)width * 4 &&
        (uint64_t)row * (height - 1) + (uint32_t)width * 4 <= mem->size &&
        xbox_BgfxTexture(handle.idx);
    if (valid)
        valid = xbox_NvTextureUpdate(&textures[handle.idx], x, y, width, height, mem->data, row);
    free((void*)mem);
    if (!valid)
        fail("unsupported or invalid texture update");
}

#if defined(RS3D_NV2A_BORROW_RGBA)
void xbox_BgfxUploadBorrowedRGBA8(uint16_t id,uint16_t width,uint16_t height,
                                  const uint8_t *pixels,uint32_t size)
{
    // Fixed contract: one whole base layer at (0,0), packed RGBA rows.
    // This directly consumes the caller's bytes through the same checked,
    // synchronous native update. No ownership transfer on success or error.
    const uint32_t pitch=(uint32_t)width*4;
    if (!width || !height || (uint64_t)pitch*height>size ||
        !xbox_BgfxTexture(id) ||
        !xbox_NvTextureUpdate(&textures[id],0,0,width,height,pixels,pitch))
        fail("unsupported or invalid texture update");
}
#endif

void bgfx_destroy_texture(bgfx_texture_handle_t handle)
{
    if (!xbox_BgfxTexture(handle.idx))
        fail("invalid texture destruction");
    xbox_NvTextureDestroy(&textures[handle.idx]);
}
#endif
