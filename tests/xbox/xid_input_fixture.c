// Native USB/XID ownership plus separately labelled synthetic mapping cases.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "xbox/xid_input.h"
#include <xid_driver.h>
volatile uint32_t xbox_input_receipt[24];
static void require(bool yes,unsigned stop){
    if(yes)return;
    xbox_input_receipt[22]=stop;xbox_input_receipt[23]=0x4641494c;
    for(;;)Sleep(1000);
}
int main(void){
    xbox_input_receipt[0]=0x5253494e;
    GsysJoystickState s;
    uint8_t b[20]={0,20};
    require(xbox_XidDecode(b,20,&s)&&s.valid&&s.buttons==0&&!s.x&&!s.y&&!s.z&&s.pov[0]==-1,1);
    const uint8_t full[20]={0,20,0xf9,0,33,32,255,33,255,33,255,0,
        0xff,0x7f,0,0x80,0,0x80,0xff,0x7f};
    require(xbox_XidDecode(full,20,&s)&&s.x==1024&&s.y==1024&&s.rx==-1024&&s.ry==-1024&&s.z==1024,2);
    require(s.buttons==0x7fd&&s.pov[0]==450&&s.pov[1]==-1,3);
    xbox_input_receipt[1]=s.buttons;xbox_input_receipt[2]=s.pov[0];
    for(unsigned n=0;n<20;++n)require(!xbox_XidDecode(full,n,&s)&&!s.valid,4);
    b[1]=19;require(!xbox_XidDecode(b,20,&s)&&!s.valid,5);
    b[1]=20;b[2]=3;require(xbox_XidDecode(b,20,&s)&&s.pov[0]==-1,6);
    // This is real native USB enumeration, not the synthetic samples above.
    require(xbox_XidInit(),7);
    unsigned max=0,valid=0,seen=0;
    for(unsigned frame=0;frame<100;++frame){
        xbox_XidPoll();unsigned count=xbox_XidCount();
        require(count<=4,8);
        if(count>max)max=count;
        for(unsigned i=0;i<count;++i){
            XboxPadIdentity id;require(xbox_XidIdentity(i,&id)&&id.uid>0,9);
            seen++;
            if(xbox_XidState(i,&s)){
                require(s.valid&&s.x>=-1024&&s.x<=1024&&s.y>=-1024&&s.y<=1024,10);
                valid++;xbox_input_receipt[6]=s.buttons;
                xbox_input_receipt[7]=(uint16_t)s.x|((uint32_t)(uint16_t)s.y<<16);
            }else require(!s.valid,11);
        }
        require(!xbox_XidState(count,&s)&&!s.valid,12);
        Sleep(10);
    }
    xbox_input_receipt[3]=max;xbox_input_receipt[4]=seen;xbox_input_receipt[5]=valid;
    // Record actual driver-visible descriptor metadata separately from
    // qualification and completed reports.
    unsigned found=0;
    for(xid_dev_t *d=usbh_xid_get_device_list();d&&found<4;d=d->next){
        xbox_input_receipt[9+found]=(uint32_t)d->idVendor|((uint32_t)d->idProduct<<16);
        xbox_input_receipt[13+found]=(uint32_t)d->xid_desc.bType|((uint32_t)d->xid_desc.bSubType<<8)|
            ((uint32_t)d->xid_desc.bMaxInputReportSize<<16)|((uint32_t)d->xid_desc.bMaxOutputReportSize<<24);
        ++found;
    }
    xbox_input_receipt[17]=found;
    xbox_XidShutdown();require(!xbox_XidCount()&&!xbox_XidState(0,&s)&&!s.valid,13);
    xbox_input_receipt[8]=1;xbox_input_receipt[23]=0x50415353;
    for(;;)Sleep(1000);
}
