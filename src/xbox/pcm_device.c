// Native PCM output for the existing MusyX DirectSound buffer contract.
// This adapter consumes the original mixer's PCM; it does not create music,
// read title assets, or simulate a play cursor in the absence of hardware.
#if defined(NXDK)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "musyx/types.h"

enum { OK=0,FAIL=(int)0x80004005 };
typedef struct Buffer {
    DS_IDirectSoundBufferVtbl *vtbl;
    DS_WAVEFORMATEX format;
    SDL_AudioDeviceID id;
    u8 *data;
    u32 size,cursor;
    bool playing,locked;
    unsigned refs;
} Buffer;
static bool audio_initialized;
static unsigned devices;
#if defined(RS3D_PCM_PATTERN_FIXTURE)
// Generic non-musical PCM diagnostic. Record byte count and rolling
// checksum only, not the samples, from the actual SDL callback.
volatile uint32_t xbox_pcm_pattern_bytes;
volatile uint32_t xbox_pcm_pattern_hash;
volatile uint32_t xbox_pcm_pattern_callbacks;
#endif

static bool open_audio(void)
{
    if(audio_initialized)return true;
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return false;
    audio_initialized=true;return true;
}
static bool format_ok(const DS_WAVEFORMATEX *f)
{
    return f&&f->wFormatTag==1&&(f->nChannels==1||f->nChannels==2)&&
        (f->wBitsPerSample==8||f->wBitsPerSample==16)&&
        f->nSamplesPerSec>=8000&&f->nSamplesPerSec<=48000&&
        f->nBlockAlign==f->nChannels*(f->wBitsPerSample/8)&&
        f->nAvgBytesPerSec==f->nBlockAlign*f->nSamplesPerSec;
}
static void SDLCALL feed(void *ctx,Uint8 *out,int bytes)
{
    Buffer *b=ctx;u8 silence=b->format.wBitsPerSample==8?0x80:0;
    memset(out,silence,bytes);
    if(!b->playing||!b->data||!b->size)return;
    unsigned left=(unsigned)bytes-(unsigned)bytes%b->format.nBlockAlign;
#if defined(RS3D_PCM_PATTERN_FIXTURE)
    ++xbox_pcm_pattern_callbacks;
#endif
    while(left){
        unsigned n=b->size-b->cursor;if(n>left)n=left;
        memcpy(out,b->data+b->cursor,n);
#if defined(RS3D_PCM_PATTERN_FIXTURE)
        uint32_t h=xbox_pcm_pattern_hash;
        for(unsigned i=0;i<n;++i)h=(h^out[i])*16777619u;
        xbox_pcm_pattern_hash=h;
        xbox_pcm_pattern_bytes+=n;
#endif
        out+=n;left-=n;b->cursor=(b->cursor+n)%b->size;
    }
}
static s32 WINAPI query(Buffer *b,const void *iid,void **out)
{
    (void)b;(void)iid;if(out)*out=NULL;return FAIL; // timer path, no fake notification events
}
static s32 WINAPI addref(Buffer *b){return b?(s32)++b->refs:0;}
static s32 WINAPI release(Buffer *b)
{
    if(!b||b->locked)return FAIL;
    if(--b->refs)return (s32)b->refs;
    if(b->id)SDL_CloseAudioDevice(b->id);
    free(b->data);free(b);return 0;
}
static s32 WINAPI caps(Buffer *b,DS_BUFFERCAPS *c)
{
    if(!b||!c||c->dwSize!=sizeof *c)return FAIL;
    c->dwFlags=0;c->dwBufferBytes=b->size;c->dwUnlockTransferRate=0;c->dwPlayCpuOverhead=0;
    return OK;
}
static s32 WINAPI position(Buffer *b,u32 *play,u32 *write)
{
    if(!b||!b->id||!play||!write||b->locked)return FAIL;
    SDL_LockAudioDevice(b->id);*play=*write=b->cursor;SDL_UnlockAudioDevice(b->id);return OK;
}
static s32 WINAPI status(Buffer *b,u32 *out)
{
    if(!b||!out)return FAIL;
    *out=b->playing?1:0;return OK;
}
static s32 WINAPI lock(Buffer *b,u32 at,u32 bytes,void **p1,u32 *n1,void **p2,u32 *n2,u32 flags)
{
    if(!b||!b->data||!b->id||b->locked||!p1||!n1||!p2||!n2||flags||
        at>=b->size||!bytes||bytes>b->size)return FAIL;
    SDL_LockAudioDevice(b->id);b->locked=true;
    *p1=b->data+at;*n1=bytes<b->size-at?bytes:b->size-at;
    *n2=bytes-*n1;*p2=*n2?b->data:NULL;return OK;
}
static s32 WINAPI unlock(Buffer *b,void *p1,u32 n1,void *p2,u32 n2)
{
    (void)p1;(void)n1;(void)p2;(void)n2;
    if(!b||!b->locked||!b->id)return FAIL;
    b->locked=false;SDL_UnlockAudioDevice(b->id);return OK;
}
static s32 WINAPI play(Buffer *b,u32 reserved,u32 priority,u32 flags)
{
    if(!b||!b->id||b->locked||reserved||priority||flags!=1)return FAIL;
    SDL_LockAudioDevice(b->id);
#if defined(RS3D_PCM_PATTERN_FIXTURE)
    xbox_pcm_pattern_bytes=xbox_pcm_pattern_callbacks=0;
    xbox_pcm_pattern_hash=2166136261u;
#endif
    b->playing=true;SDL_UnlockAudioDevice(b->id);
    SDL_PauseAudioDevice(b->id,0);return OK;
}
static s32 WINAPI stop(Buffer *b)
{
    if(!b||!b->id||b->locked)return FAIL;
    SDL_PauseAudioDevice(b->id,1);
    SDL_LockAudioDevice(b->id);b->playing=false;b->cursor=0;
    memset(b->data,b->format.wBitsPerSample==8?0x80:0,b->size);
    SDL_UnlockAudioDevice(b->id);return OK;
}
static s32 WINAPI setformat(Buffer *b,const DS_WAVEFORMATEX *f)
{
    if(!b||b->id||!format_ok(f))return FAIL;
    b->format=*f;return OK;
}
static s32 WINAPI volume(Buffer *b,s32 v){return b&&v==0?OK:FAIL;}
static s32 WINAPI restore(Buffer *b){return b&&b->id?OK:FAIL;}

static DS_IDirectSoundBufferVtbl bv={
    .QueryInterface=query,.AddRef=addref,.Release=release,.GetCaps=caps,
    .GetCurrentPosition=position,.GetStatus=status,.Lock=lock,.Play=play,.SetFormat=setformat,
    .SetVolume=volume,.Stop=stop,.Unlock=unlock,.Restore=restore,
};
static s32 WINAPI create_buffer(void *ds,const DS_BUFFERDESC *desc,Buffer **out,void *outer)
{
    if(out)*out=NULL;
    if(!ds||!desc||desc->dwSize!=sizeof *desc||!out||outer)return FAIL;
    Buffer *b=calloc(1,sizeof *b);if(!b)return FAIL;
    b->vtbl=&bv;b->refs=1;
    if(desc->dwFlags&1){*out=b;return OK;} // primary format control, no fake playback
    if(!format_ok(desc->lpwfxFormat)||!desc->dwBufferBytes||
        desc->dwBufferBytes%desc->lpwfxFormat->nBlockAlign){free(b);return FAIL;}
    b->format=*desc->lpwfxFormat;b->size=desc->dwBufferBytes;
    b->data=malloc(b->size);
    if(!b->data){free(b);return FAIL;}
    memset(b->data,b->format.wBitsPerSample==8?0x80:0,b->size);
    SDL_AudioSpec want={0},got={0};
    want.freq=(int)b->format.nSamplesPerSec;
    want.format=b->format.wBitsPerSample==8?AUDIO_U8:AUDIO_S16LSB;
    want.channels=(Uint8)b->format.nChannels;
    want.samples=1024;want.callback=feed;want.userdata=b;
    // SDL converts to the actual Xbox hardware mode; the callback must
    // keep the original requested PCM contract.
    b->id=SDL_OpenAudioDevice(NULL,0,&want,&got,0);
    if(!b->id||got.freq!=want.freq||got.format!=want.format||got.channels!=want.channels){
        if(b->id)SDL_CloseAudioDevice(b->id);
        re_Log("Xbox PCM output unavailable: %s",SDL_GetError());free(b->data);free(b);return FAIL;
    }
    *out=b;return OK;
}
static s32 WINAPI device_caps(void *ds,u32 *c){if(!ds||!c||c[0]!=0x60)return FAIL;c[1]=2|8;return OK;}
static s32 WINAPI cooperate(void *ds,void *hwnd,u32 level){(void)hwnd;return ds&&level==3?OK:FAIL;}
static s32 WINAPI device_release(void *ds){
    if(!ds||!devices)return 0;
    if(--devices==0&&audio_initialized){SDL_QuitSubSystem(SDL_INIT_AUDIO);audio_initialized=false;}
    // The original ds_Shutdown tests this wrapper's nonzero result.
    return 1;
}
static DS_IDirectSoundVtbl dv={.Release=device_release,.CreateSoundBuffer=create_buffer,
    .GetCaps=device_caps,.SetCooperativeLevel=cooperate};
static DS_IDirectSound device={&dv};

s32 WINAPI DirectSoundCreate(void *guid,void **out,void *outer)
{
    if(out)*out=NULL;
    if(!out||guid||outer||devices||!open_audio())return FAIL;
    devices++;*out=&device;return OK;
}
s32 WINAPI DirectSoundEnumerateA(void *callback,void *context)
{
    if(!callback||!open_audio())return FAIL;
    s32(WINAPI *found)(void *,const char *,const char *,void *)=callback;
    found(NULL,"Xbox native PCM","SDL2 Xbox",context);return OK;
}
#endif
