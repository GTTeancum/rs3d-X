// Actual native GSYS input entry, buffer registration and poll, no fake pad.
#include <windows.h>
#include <hal/debug.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "re/hook.h"
#include "gsys/input.h"
#include "xbox/xid_input.h"
unsigned char re_image[0x400000] __asm__("re_image");
volatile uint32_t xbox_gsys_input_receipt[24];
static void require(bool yes,unsigned stop){
    if(yes)return;
    xbox_gsys_input_receipt[22]=stop;xbox_gsys_input_receipt[23]=0x4641494c;
    for(;;)Sleep(1000);
}
static void* __stdcall TestMalloc(u32 size,u32 tag){(void)tag;return malloc(size);}
static void __stdcall TestFree(void *p){free(p);}
static void __fastcall TestLogLine(const char *s){debugPrint("%s\n",s);}
static void __cdecl TestLog(const char *fmt,...){
    char b[256];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);
    debugPrint("%s\n",b);
}
RE_HOOK(0x005846F0,TestMalloc);
RE_HOOK(0x00584960,TestFree);
RE_HOOK(0x00587A10,TestLogLine);
RE_HOOK(0x00587A50,TestLog);
// No recorded input is requested in this donor-free fixture.
static unsigned replay_calls;
void re_ReplayOverlay(GsysKeyboardState *kb,GsysMouseState *mouse){(void)kb;(void)mouse;++replay_calls;}
u8 __cdecl gsys_InitInput(void);
void __cdecl gsys_ShutdownInput(void);
u8 __fastcall gsys_SetInputBuffer(u8 kind,void *buf);
u8 __cdecl gsys_PollInput(void);
u8 __fastcall gsys_GetInputDeviceInfo(GsysInputDevices *out);
int WINAPI rs3d_xbox_import_StringFromGUID2(const void *guid,wchar_t *out,int count);
int main(void)
{
    xbox_gsys_input_receipt[0]=0x52534749;
    require(gsys_InitInput(),1);
    GsysJoystickState pads[4]={0};GsysMouseState mouse={0};GsysKeyboardState kb={0};
    GsysInputDevices devices={0};
    require(gsys_GetInputDeviceInfo(&devices),2);
    require(!devices.mouse.present&&!devices.keyboard.present,3);
    require(gsys_SetInputBuffer(GSYS_INPUT_JOYSTICK,pads)==(xbox_XidCount()!=0),4);
    require(gsys_SetInputBuffer(GSYS_INPUT_KEYBOARD,&kb)&&gsys_SetInputBuffer(GSYS_INPUT_MOUSE,&mouse),5);
    unsigned valid=0,max=0;
    for(unsigned i=0;i<100;++i){
        require(gsys_PollInput(),6);
        require(!kb.valid&&!mouse.valid,7);
        unsigned count=xbox_XidCount();if(count>max)max=count;
        for(unsigned j=0;j<4;++j){
            if(j>=count)require(!pads[j].valid,8);
            if(pads[j].valid){require(devices.joysticks[j].present||count>0,9);++valid;}
        }
        Sleep(10);
    }
    xbox_gsys_input_receipt[1]=max;xbox_gsys_input_receipt[2]=valid;
    xbox_gsys_input_receipt[3]=replay_calls;require(replay_calls==100,10);
    const uint8_t guid[]={0x67,0x45,0x23,0x01,0xab,0x89,0xef,0xcd,1,2,3,4,5,6,7,8};
    wchar_t wide[39];const char *expected="{01234567-89AB-CDEF-0102-030405060708}";
    require(rs3d_xbox_import_StringFromGUID2(guid,wide,39)==39,11);
    for(unsigned j=0;j<39;++j)require(wide[j]==(wchar_t)expected[j],12);
    require(rs3d_xbox_import_StringFromGUID2(guid,wide,38)==0,13);
    gsys_ShutdownInput();require(!xbox_XidCount(),14);
    xbox_gsys_input_receipt[4]=1;xbox_gsys_input_receipt[23]=0x50415353;
    for(;;)Sleep(1000);
}
