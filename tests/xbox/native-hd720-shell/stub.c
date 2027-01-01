// Frontend/game/resource systems aren't part of this synthetic native HAL
// proof. No game logic or original data is simulated. Inactive entrypoints trap.
#include <stdlib.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "xbox/modern_submit.h"
#include "xbox/bgfx_texture.h"
#include "xbox/hd720_device.h"
D3DState g_menuScaleD3D;
ModernOptions g_modernOptions;
u8 modern_drawingEyes;
u32 hmap_Init(void){return 1;}
void hmap_Shutdown(void){}
void modern_FreeVerts(void){}
int modern_AllocVerts(void){return 1;}
volatile uint32_t xbox_hd_shell_reset_count,xbox_hd_shell_reset_domain;
void modern_ResetState(void){++xbox_hd_shell_reset_count;xbox_hd_shell_reset_domain=xbox_HdIsMission();}
void modern_TexDestroyPending(void){}
ModernOptions modern_Used(void){return g_modernOptions;}
u16 modern_TexBind(u16 x){(void)x;abort();}
const XboxNvTexture *xbox_BgfxTexture(uint16_t x){(void)x;abort();}
bool xbox_ModernSubmitDraws(const ModernVert*v,uint32_t n,const ModernDraw*d,uint32_t count,XboxModernTextureResolver r,void*c,XboxModernSubmitStats*s){(void)v;(void)n;(void)d;(void)count;(void)r;(void)c;(void)s;abort();}
void re_Log(const char *fmt,...){(void)fmt;}
