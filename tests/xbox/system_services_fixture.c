// Native console services: no title data or fabricated drive information.
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <string.h>
#include "xbox/win32_compat.h"
#include "xbox/storage.h"
volatile uint32_t xbox_system_receipt[24];
static void require(bool ok,unsigned step)
{
    if(ok)return;
    xbox_system_receipt[22]=step;xbox_system_receipt[23]=0x4641494c;
    for(;;)Sleep(1000);
}
int main(void)
{
    xbox_system_receipt[0]=0x52535359;
    require(xbox_MountWritable(),1);
    MEMORYSTATUS ms={.dwLength=sizeof ms};GlobalMemoryStatus(&ms);
    xbox_system_receipt[1]=ms.dwTotalPhys;xbox_system_receipt[2]=ms.dwAvailPhys;
    require(ms.dwTotalPhys==64u*1024*1024&&ms.dwAvailPhys>0&&ms.dwAvailPhys<ms.dwTotalPhys,2);
    require(ms.dwMemoryLoad>0&&ms.dwMemoryLoad<100&&!ms.dwTotalPageFile,3);
    xbox_system_receipt[3]=GetDriveTypeA("D:\\");
    xbox_system_receipt[4]=GetDriveTypeA("E:\\");
    require(GetDriveTypeA("Q:\\")==DRIVE_NO_ROOT_DIR,4);
    require(xbox_system_receipt[3]==DRIVE_CDROM&&xbox_system_receipt[4]==DRIVE_FIXED,5);
    char label[128]={0},fs[128]={0};DWORD serial,max,flags;
    BOOL ok=GetVolumeInformationA("D:\\",label,sizeof label,&serial,&max,&flags,fs,sizeof fs);
    xbox_system_receipt[5]=ok;xbox_system_receipt[6]=serial;
    // A blank filesystem label can be legitimate. Do not invent one.
    require(ok&&max>0,6);
    xbox_system_receipt[7]=max;xbox_system_receipt[8]=flags;
    SYSTEMTIME t={.wYear=2026,.wMonth=12,.wDay=31,.wHour=15,.wMinute=7,.wSecond=9};
    char date[20],time[20];WORD dos_date,dos_time;FILETIME ft;
    require(GetDateFormatA(0x400,1,&t,NULL,date,sizeof date)==11&&!strcmp(date,"12/31/2026"),7);
    require(GetTimeFormatA(0x400,0x80000000,&t,NULL,time,sizeof time)==11&&!strcmp(time,"3:07:09 PM"),8);
    require(!GetTimeFormatA(0x400,0x80000000,&t,NULL,time,4),9);
    require(SystemTimeToFileTime(&t,&ft)&&FileTimeToDosDateTime(&ft,&dos_date,&dos_time),10);
    require(dos_date==((46<<9)|(12<<5)|31)&&dos_time==((15<<11)|(7<<5)|4),11);
    xbox_system_receipt[9]=dos_date;xbox_system_receipt[10]=dos_time;
    BYTE state[256]={0};WORD out=0;
    require(ToAscii('A',0,state,&out,0)==1&&out=='a',12);
    state[0x10]=0x80;
    require(ToAscii('1',0,state,&out,0)==1&&out=='!'&&ToAscii(0x25,0,state,&out,0)==0,13);
    xbox_system_receipt[11]=1;xbox_system_receipt[23]=0x50415353;
    for(;;)Sleep(1000);
}
