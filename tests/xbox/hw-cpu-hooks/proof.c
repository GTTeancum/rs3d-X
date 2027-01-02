#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>
#include <setjmp.h>
#include "xbox/hw_profile.h"
#define XBOX_HW_SUBMIT 1
#ifndef LEGACY
#define LEGACY 0
#endif
#if LEGACY
#define RS3D_NV2A_PROFILE 1
#endif
typedef uint32_t u32,DWORD;typedef uint8_t u8;typedef float f32;typedef int ModernVert,ModernDraw;
typedef struct {int texels,ao;} ModernRt;
typedef struct {uint32_t inputTriangles,outputTriangles,clippedAway,packets,textureBinds;} XboxModernSubmitStats;
#define MODERN_LIGHT_ORIGINAL 0
static int up=1,locked,modern_drawingEyes,front,resolve,seq,stop,done;static jmp_buf env;static char order[64];static int len;
#if LEGACY
static struct {u32 window_start,submits,draws,packets,input,output,clipped,begin_ms,submit_ms,end_ms;} profile;
static unsigned GetTickCount(void){return 10u*(unsigned)seq;}
#endif
static void mark(int c){order[len++]=c;order[len]=0;}
static void fatal(const char*s){assert(s);mark('!');longjmp(env,1);}
static void modern_TexDestroyPending(void){mark('T');}
static bool xbox_NvBeginPicture(unsigned f,bool clear,unsigned col){assert(f==1&&!clear&&!col);mark('B');return stop!=1;}
static bool xbox_ModernSubmitDraws(const ModernVert*v,u32 c,ModernDraw*d,u32 n,int r,void*ctx,XboxModernSubmitStats*s){assert(v&&d&&c==15&&n==3&&r==0&&!ctx);mark('D');*s=(XboxModernSubmitStats){5,8,1,3,2};return stop!=2;}
static bool xbox_NvEndExtra(void){mark('E');return stop!=3;}
uint64_t xbox_HwProfileNow(void){mark('t');return (uint64_t)++seq;}
static uint64_t row[9];void xbox_HwProfileSubmit(uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint32_t e,uint32_t f,uint32_t g,uint32_t h,uint32_t i){uint64_t s[]={a,b,c,d,e,f,g,h,i};memcpy(row,s,sizeof row);++done;mark('S');}
#include "actual.inl"
int main(void){ModernVert v;ModernDraw d;ModernRt rt={0};
 for(stop=0;stop<=4;stop++){
  seq=len=done=0;memset(row,0,sizeof row);
  if(!setjmp(env))modern_Submit(&v,stop==4?0:15,&d,stop==4?0:3,0,0,0,&rt);
  if(stop==0){uint64_t ex[]={1,2,3,4,5,8,1,3,2};assert(!strcmp(order,"tTBtDtEtS")&&done==1&&!memcmp(ex,row,sizeof row));}
  if(stop==1)assert(!strcmp(order,"tTB!")&&!done);if(stop==2)assert(!strcmp(order,"tTBtD!")&&!done);if(stop==3)assert(!strcmp(order,"tTBtDtE!")&&!done);
  if(stop==4){uint64_t ex[]={1,2,2,2,0,0,0,0,0};assert(!strcmp(order,"tTtS")&&done==1&&!memcmp(ex,row,sizeof row));}
 }
 puts("PASS exact native-submit source: ordered clock brackets/positive counts, three faults cannot seal, measured empty list (no GPU calls)");}
