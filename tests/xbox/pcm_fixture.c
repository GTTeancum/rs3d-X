#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "musyx/types.h"
s32 WINAPI DirectSoundCreate(void *guid,void **out,void *outer);
s32 WINAPI DirectSoundEnumerateA(void *callback,void *ctx);
UINT WINAPI rs3d_xbox_import_timeSetEvent(UINT ms,UINT resolution,void *fn,DWORD_PTR user,UINT mode);
UINT WINAPI rs3d_xbox_import_timeKillEvent(UINT id);
volatile uint32_t xbox_pcm_receipt[24];
static volatile LONG ticks;
static void require(bool yes,unsigned step){
    if(yes)return;
    xbox_pcm_receipt[22]=step;xbox_pcm_receipt[23]=0x4641494c;
    for(;;)Sleep(1000);
}
void re_Log(const char *fmt,...){(void)fmt;}
static s32 WINAPI found(void *guid,const char *name,const char *module,void *ctx){
    (void)name;(void)module;(void)ctx;require(guid==NULL,1);return 0;
}
static void WINAPI tick(UINT id,UINT msg,DWORD_PTR user,DWORD_PTR a,DWORD_PTR b){
    (void)id;(void)msg;(void)user;(void)a;(void)b;InterlockedIncrement(&ticks);
}
int main(void){
    xbox_pcm_receipt[0]=0x52535043;
    require(DirectSoundEnumerateA((void*)found,NULL)==0,2);
    DS_IDirectSound *dev=NULL;
    require(DirectSoundCreate(NULL,(void**)&dev,NULL)==0&&dev,3);
    typedef s32(WINAPI *Create)(void*,const DS_BUFFERDESC*,void**,void*);
    DS_WAVEFORMATEX f={1,2,22050,88200,4,16,0};
    DS_BUFFERDESC d={sizeof d,0x14000,88200*2,0,&f};
    DS_IDirectSoundBuffer *buf=NULL;
    require(((Create)dev->vtbl->CreateSoundBuffer)(dev,&d,(void**)&buf,NULL)==0&&buf,4);
    typedef s32(WINAPI *Lock)(void*,u32,u32,void**,u32*,void**,u32*,u32);
    typedef s32(WINAPI *Unlock)(void*,void*,u32,void*,u32);
    void *a,*b;u32 n,m;
    require(((Lock)buf->vtbl->Lock)(buf,d.dwBufferBytes-64,128,&a,&n,&b,&m,0)==0&&n==64&&m==64,5);
    memset(a,0,n);memset(b,0,m);require(((Unlock)buf->vtbl->Unlock)(buf,a,n,b,m)==0,6);
    typedef s32(WINAPI *Play)(void*,u32,u32,u32);
    typedef s32(WINAPI *Position)(void*,u32*,u32*);
    typedef s32(WINAPI *Void)(void*);
    require(((Play)buf->vtbl->Play)(buf,0,0,1)==0,7);
    UINT timer=rs3d_xbox_import_timeSetEvent(20,0,(void*)tick,0,1);require(timer!=0,8);
    Sleep(400);
    u32 play=0,write=0;
    require(((Position)buf->vtbl->GetCurrentPosition)(buf,&play,&write)==0&&play>0&&play<d.dwBufferBytes,9);
    xbox_pcm_receipt[1]=play;xbox_pcm_receipt[2]=write;
    require(rs3d_xbox_import_timeKillEvent(timer)==0,10);
    LONG snapshot=ticks;Sleep(100);require(snapshot>=2&&snapshot==ticks,11);
    xbox_pcm_receipt[3]=snapshot;
    xbox_pcm_receipt[5]=1;
    require(((Void)buf->vtbl->Stop)(buf)==0,12);
    xbox_pcm_receipt[5]=2;
    require(((Void)buf->vtbl->Release)(buf)==0,13);
    xbox_pcm_receipt[5]=3;
    require(((Void)dev->vtbl->Release)(dev)==1,14);
    xbox_pcm_receipt[5]=4;
    xbox_pcm_receipt[4]=1;xbox_pcm_receipt[23]=0x50415353;
    for(;;)Sleep(1000);
}
