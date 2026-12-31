#if defined(NXDK) || defined(RS3D_XID_FIXTURE)
#include "xbox/xid_input.h"
#include <string.h>

// Same range/deadzone as SetAxis in gsys_input_di.c and the existing
// upstream pad adapter (12% thumbstick, original 512/10000 trigger axis).
static int16_t axis(int32_t v,int32_t part)
{
    int32_t d=32768*part/10000;
    if(v>d)return (int16_t)((v-d)*1024/(32767-d));
    if(v<-d)return (int16_t)(-((-v-d)*1024/(32768-d)));
    return 0;
}
static int16_t le16(const uint8_t *b){return (int16_t)((uint16_t)b[0]|((uint16_t)b[1]<<8));}
bool xbox_XidDecode(const uint8_t *b,unsigned size,GsysJoystickState *out)
{
    if(!out)return false;
    memset(out,0,sizeof *out);
    for(unsigned i=0;i<4;++i)out->pov[i]=-1;
    if(!b||size!=20||b[0]!=0||b[1]!=20)return false;
    uint16_t digital=(uint16_t)le16(b+2);
    out->x=axis(le16(b+12),1200);
    out->y=axis(~le16(b+14),1200);
    out->rx=axis(le16(b+16),1200);
    out->ry=axis(~le16(b+18),1200);
    out->z=axis((int32_t)b[10]*32767/255-(int32_t)b[11]*32767/255,512);
    out->axisMask=JOYAXISF_X|JOYAXISF_Y|JOYAXISF_Z|JOYAXISF_RX|JOYAXISF_RY;
    for(unsigned i=0;i<4;++i)if(b[4+i]>0x20)out->buttons|=1u<<i;
    if(b[9]>0x20)out->buttons|=1u<<4; // white = left shoulder
    if(b[8]>0x20)out->buttons|=1u<<5; // black = right shoulder
    if(digital&0x20)out->buttons|=1u<<6; // Back
    if(digital&0x10)out->buttons|=1u<<7; // Start
    if(digital&0x40)out->buttons|=1u<<8;
    if(digital&0x80)out->buttons|=1u<<9;
    if(b[10]>127)out->buttons|=1u<<10;
    if(b[11]>127)out->buttons|=1u<<11;
    // The game's POV is measured in tenths of a degree, unlike the
    // DirectInput API (hundredths). Opposed directions are centred.
    static const int16_t pov[16]={-1,0,1800,-1,2700,3150,2250,-1,900,450,1350,-1,-1,-1,-1,-1};
    out->pov[0]=pov[digital&15];
    out->valid=1;
    return true;
}

#ifdef NXDK
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <usbh_lib.h>
#include <xid_driver.h>
#include <hub.h>

typedef struct Slot {
    xid_dev_t *dev;
    XboxPadIdentity id;
    uint32_t sdk_uid;
    volatile DWORD received;
    volatile LONG seq;
    volatile bool valid;
    uint8_t bytes[20];
} Slot;
static Slot slots[4];
static volatile bool running;
static bool core_initialized;
static uint32_t generation;

static uint8_t port_of(xid_dev_t *d)
{
    UDEV_T *u=d->iface?d->iface->udev:NULL;
    bool hub=(XboxHardwareInfo.Flags&XBOX_HW_FLAG_INTERNAL_USB_HUB)!=0;
    while(u){
        UDEV_T *p=u->parent&&u->parent->iface?u->parent->iface->udev:NULL;
        if((hub&&p&&!p->parent)||(!hub&&!p)){
            static const uint8_t physical[5]={0,3,4,1,2};
            return u->port_num<=4?physical[u->port_num]:0;
        }
        u=p;
    }
    return 0;
}
static Slot *slot_for(xid_dev_t *dev)
{
    for(unsigned i=0;i<4;++i)if(slots[i].dev==dev&&slots[i].sdk_uid==dev->uid)return &slots[i];
    return NULL;
}
static void receipt(UTR_T *u)
{
    xid_dev_t *d=u?(xid_dev_t*)u->context:NULL;
    if(!d||!running)return;
    Slot *s=slot_for(d);if(!s)return;
    // Single IRQ-side writer; publish a complete packet with an even sequence.
    InterlockedIncrement(&s->seq);
    s->valid=u->bIsTransferDone&&u->status==USBH_OK&&u->xfer_len==20&&
        u->buff&&u->buff[0]==0&&u->buff[1]==20;
    if(s->valid){memcpy(s->bytes,u->buff,20);s->received=GetTickCount();}
    InterlockedIncrement(&s->seq);
    // The game thread schedules the next actual transfer after this
    // completed UTR. Never convert an invalid or unfinished transfer.
}
static bool qualified(xid_dev_t *d)
{
    return d&&d->iface&&d->xid_desc.bType==XID_TYPE_GAMECONTROLLER&&
        (d->xid_desc.bSubType==1||d->xid_desc.bSubType==2)&&
        d->xid_desc.bMaxInputReportSize==sizeof(xid_gamepad_in);
}
static void connect(xid_dev_t *d,int result)
{
    if(!running||result||!qualified(d)||slot_for(d))return;
    for(unsigned i=0;i<4;++i)if(!slots[i].dev){
        Slot *s=&slots[i];memset(s,0,sizeof *s);
        if(++generation==0)++generation;
        s->sdk_uid=d->uid;
        s->id=(XboxPadIdentity){generation,d->idVendor,d->idProduct,port_of(d),d->xid_desc.bSubType};
        s->dev=d;break;
    }
}
static void disconnect(xid_dev_t *d,int result)
{
    (void)result;Slot *s=slot_for(d);
    // SDK cancels every UTR before invoking disconnect.
    if(s){s->valid=false;s->dev=NULL;memset(&s->id,0,sizeof s->id);}
}
bool xbox_XidInit(void)
{
    if(running)return false;
    if(!core_initialized){usbh_core_init();usbh_xid_init();core_initialized=true;}
    memset(slots,0,sizeof slots);running=true;
    usbh_install_xid_conn_callback(connect,disconnect);
    // As in the pinned SDK: let a normal first hub/controller enumerate.
    for(unsigned i=0;i<500;++i){usbh_pooling_hubs();Sleep(1);}
    for(xid_dev_t *d=usbh_xid_get_device_list();d;d=d->next)connect(d,0);
    xbox_XidPoll();return true;
}
void xbox_XidShutdown(void)
{
    if(!running)return;
    running=false;
    usbh_install_xid_conn_callback(NULL,NULL);
    // Abort our pending reads; the SDK owns release of the UTR allocations.
    // A cancellation receipt cannot be accepted after running=false.
    for(unsigned i=0;i<4;++i)if(slots[i].dev)
        for(unsigned n=0;n<XID_MAX_TRANSFER_QUEUE;++n){
            UTR_T *u=slots[i].dev->utr_list[n];
            if(u&&u->func==receipt&&!u->bIsTransferDone)usbh_quit_utr(u);
        }
    memset(slots,0,sizeof slots);
}
void xbox_XidPoll(void)
{
    if(!running)return;
    usbh_pooling_hubs();
    for(unsigned i=0;i<4;++i){
        Slot *s=&slots[i];if(!s->dev)continue;
        int r=usbh_xid_read(s->dev,0,receipt);
        if(r!=USBH_OK&&r!=HID_RET_XFER_IS_RUNNING){
            s->valid=false;
        }
    }
}
static Slot *indexed(unsigned i)
{
    if(!running)return NULL;
    for(unsigned n=0;n<4;++n)if(slots[n].dev){if(!i)return &slots[n];--i;}
    return NULL;
}
unsigned xbox_XidCount(void)
{
    unsigned n=0;for(unsigned i=0;i<4;++i)n+=slots[i].dev!=NULL;return running?n:0;
}
bool xbox_XidIdentity(unsigned i,XboxPadIdentity *out)
{
    Slot *s=indexed(i);if(!s||!out)return false;
    *out=s->id;return true;
}
bool xbox_XidState(unsigned i,GsysJoystickState *out)
{
    if(!out)return false;
    memset(out,0,sizeof *out);for(unsigned k=0;k<4;++k)out->pov[k]=-1;
    Slot *s=indexed(i);if(!s)return false;
    uint8_t b[20];
#if !defined(RS3D_XID_NO_WAIT)
    // A slow frame may exceed the previous packet's lease. Poll has
    // submitted an actual USB transfer; allow its interrupt completion,
    // but never return stale bytes or change devices under this read.
    const uint32_t lease=s->id.uid;
    const DWORD start=GetTickCount();
    for(unsigned retry=0;retry<9;++retry){
        if(!running||indexed(i)!=s||s->id.uid!=lease)return false;
        for(unsigned n=0;n<3;++n){
            LONG before=InterlockedCompareExchange(&s->seq,0,0);
            if(before&1)continue;
            bool valid=s->valid;DWORD tick=s->received;memcpy(b,s->bytes,20);
            LONG after=InterlockedCompareExchange(&s->seq,0,0);
            if(before!=after||(after&1))continue;
            if(valid&&(DWORD)(GetTickCount()-tick)<=250)
                return xbox_XidDecode(b,20,out);
            break;
        }
        if(retry==8||(DWORD)(GetTickCount()-start)>=8)break;
        Sleep(1);
    }
#else
    for(unsigned n=0;n<3;++n){
        LONG before=InterlockedCompareExchange(&s->seq,0,0);
        if(before&1)continue;
        bool valid=s->valid;DWORD tick=s->received;memcpy(b,s->bytes,20);
        LONG after=InterlockedCompareExchange(&s->seq,0,0);
        if(before==after&&!(after&1))return valid&&(DWORD)(GetTickCount()-tick)<=250&&xbox_XidDecode(b,20,out);
    }
#endif
    return false;
}
#endif
#endif
