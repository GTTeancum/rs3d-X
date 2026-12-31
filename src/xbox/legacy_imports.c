// Honest failures for desktop-only APIs the native game does not use.
#if defined(NXDK)
#include <windows.h>
#include <stdint.h>
#include "re/hook.h"
#define DS_UNAVAILABLE ((LONG)0x80004005)
LONG WINAPI DirectDrawCreate(void *guid,void **out,void *outer){
    (void)guid;(void)outer;if(out)*out=NULL;
    re_Log("Desktop DirectDraw unavailable; select native Xbox NV2A.");return DS_UNAVAILABLE;
}
LONG WINAPI DirectDrawEnumerateExA(void *cb,void *ctx,DWORD flags){
    (void)cb;(void)ctx;(void)flags;return DS_UNAVAILABLE;
}
LONG WINAPI DirectInputCreateA(void *instance,DWORD version,void **out,void *outer){
    (void)instance;(void)version;(void)outer;if(out)*out=NULL;
    re_Log("Desktop DirectInput unavailable; use native XID.");return DS_UNAVAILABLE;
}
// Immersion force-feedback project files are not implemented. The XID
// provider reports no DirectInput effects, and these calls refuse them.
void *WINAPI rs3d_xbox_import__IFLoadProjectFile(const char *path,void *device){
    (void)path;(void)device;return NULL;
}
void **WINAPI rs3d_xbox_import__IFCreateEffects(void *project,const char *name,void *effect){
    (void)project;(void)name;(void)effect;return NULL;
}
uint8_t WINAPI rs3d_xbox_import__IFReleaseEffects(void *project,void **effects){
    (void)project;(void)effects;return 0;
}
void WINAPI rs3d_xbox_import__IFReleaseProject(void *project){(void)project;}
#endif
