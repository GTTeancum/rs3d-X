// Xbox has an exclusive native display, no desktop surfaces/windows.
#if defined(NXDK)
#include "re/hook.h"
#include "dx_glue/windowed.h"
#include <stdlib.h>
static void unavailable(void){re_Log("Unexpected desktop renderer call on Xbox");abort();}
int windowed_Enabled(void){return 0;}
int windowed_Fullscreen(void){return 1;}
u32 windowed_Setup(void *hwnd){(void)hwnd;unavailable();return 0;}
HRESULT_ windowed_CreateSurfaces(IDirectDraw4 *dd4,u32 w,u32 h,u32 bpp,IDirectDrawSurface4 **front){
    (void)dd4;(void)w;(void)h;(void)bpp;(void)front;unavailable();return -1;
}
void windowed_SetPictureSize(u32 w,u32 h){(void)w;(void)h;unavailable();}
void windowed_ReleaseDevice(void){unavailable();}
void windowed_PresentFlip(u32 vsync){(void)vsync;unavailable();}
void windowed_Present(void){unavailable();}
void windowed_Resize(u32 w,u32 h){(void)w;(void)h;unavailable();}
void windowed_CaptureMouse(int on){(void)on;} // no system cursor to capture
int windowed_CursorPos(s32 *x,s32 *y,s32 *w,s32 *h,int *inside){
    (void)x;(void)y;(void)w;(void)h;if(inside)*inside=0;return 0;
}
void windowed_MoveCursor(s32 x,s32 y){(void)x;(void)y;unavailable();}
void windowed_Shutdown(void){unavailable();}
#endif
