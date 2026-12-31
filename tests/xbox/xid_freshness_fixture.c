// Actual neutral USB reports across a slow game-frame gap. No synthetic
// input is admitted by this fixture.
#include <windows.h>
#include "xbox/xid_input.h"
#include <stdint.h>
volatile uint32_t xbox_xid_fresh_receipt[12];
static void stop(bool pass,unsigned stage){xbox_xid_fresh_receipt[10]=stage;xbox_xid_fresh_receipt[11]=pass?0x50415353:0x4641494c;for(;;)Sleep(1000);}
int main(void)
{
    xbox_xid_fresh_receipt[0]=0x52535846;
    if(!xbox_XidInit())stop(false,1);
    GsysJoystickState s;
    for(unsigned i=0;i<100;++i){
        xbox_XidPoll();
        if(xbox_XidCount()&&xbox_XidState(0,&s))break;
        Sleep(10);
    }
    if(!xbox_XidCount()||!xbox_XidState(0,&s))stop(false,2);
    for(unsigned i=0;i<8;++i){
        Sleep(350);   // exceed the real receipt's 250 ms freshness limit
        xbox_XidPoll();
        DWORD start=GetTickCount();
        bool immediate=xbox_XidState(0,&s);
        xbox_xid_fresh_receipt[1]+=immediate;
        if(!immediate){
            ++xbox_xid_fresh_receipt[2];
            for(unsigned j=0;j<20&&!xbox_XidState(0,&s);++j)Sleep(1);
        }
        if(!s.valid)stop(false,3);
        if(s.buttons||s.x||s.y||s.rx||s.ry||s.z||s.pov[0]!=-1)stop(false,4);
        DWORD ms=GetTickCount()-start;
        if(ms>xbox_xid_fresh_receipt[4])xbox_xid_fresh_receipt[4]=ms;
        xbox_xid_fresh_receipt[5]+=ms;
        ++xbox_xid_fresh_receipt[3];
    }
    xbox_XidShutdown();
    if(xbox_XidCount()||xbox_XidState(0,&s))stop(false,5);
    stop(true,8);
}
