#if defined(NXDK)
#include "xbox/win32_compat.h"
#include <xboxkrnl/xboxkrnl.h>
#include <stdio.h>
#include <string.h>

// Query the actual Xbox memory manager, not the PC's assumed 64 MB budget.
void WINAPI GlobalMemoryStatus(MEMORYSTATUS *ms)
{
    if(!ms||ms->dwLength!=sizeof *ms)return;
    MM_STATISTICS s={.Length=sizeof s};
    memset(ms,0,sizeof *ms);ms->dwLength=sizeof *ms;
    if(!NT_SUCCESS(MmQueryStatistics(&s)))return;
    ms->dwTotalPhys=(size_t)s.TotalPhysicalPages*4096;
    ms->dwAvailPhys=(size_t)s.AvailablePages*4096;
    ms->dwMemoryLoad=ms->dwTotalPhys?(DWORD)(100-(uint64_t)ms->dwAvailPhys*100/ms->dwTotalPhys):0;
    // No PC swap file. Xbox has a 2 GiB user-address range; reserved bytes are
    // reported by the actual memory manager (not physical availability).
    ms->dwTotalVirtual=0x80000000u;
    if(s.VirtualMemoryBytesReserved<ms->dwTotalVirtual)
        ms->dwAvailVirtual=ms->dwTotalVirtual-s.VirtualMemoryBytesReserved;
}

static HANDLE open_root(const char *root)
{
    if(!root||strlen(root)!=3||root[1]!=':'||root[2]!='\\')return INVALID_HANDLE_VALUE;
    return CreateFileA(root,0,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
        OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,NULL);
}
UINT WINAPI GetDriveTypeA(const char *root)
{
    HANDLE h=open_root(root);
    if(h==INVALID_HANDLE_VALUE)return DRIVE_NO_ROOT_DIR;
    IO_STATUS_BLOCK io;FILE_FS_DEVICE_INFORMATION d={0};
    NTSTATUS r=NtQueryVolumeInformationFile(h,&io,&d,sizeof d,FileFsDeviceInformation);
    CloseHandle(h);
    if(!NT_SUCCESS(r))return DRIVE_UNKNOWN;
    // NT I/O manager device-type and characteristics ABI of the Xbox kernel.
    if(d.DeviceType==2||d.DeviceType==3)return DRIVE_CDROM;
    if(d.Characteristics&0x10)return DRIVE_REMOTE;
    if(d.Characteristics&1)return DRIVE_REMOVABLE;
    if(d.DeviceType==7||d.DeviceType==8)return DRIVE_FIXED;
    return DRIVE_UNKNOWN;
}
BOOL WINAPI GetVolumeInformationA(const char *root,char *label,DWORD labelSize,DWORD *serial,
                                 DWORD *maxName,DWORD *flags,char *fs,DWORD fsSize)
{
    HANDLE h=open_root(root);if(h==INVALID_HANDLE_VALUE)return FALSE;
    IO_STATUS_BLOCK io;
    union { FILE_FS_VOLUME_INFORMATION v; uint8_t bytes[512]; } vol;
    union { FILE_FS_ATTRIBUTE_INFORMATION v; uint8_t bytes[512]; } attr;
    NTSTATUS r=NtQueryVolumeInformationFile(h,&io,&vol,sizeof vol,FileFsVolumeInformation);
    if(!NT_SUCCESS(r)||vol.v.VolumeLabelLength>sizeof vol.bytes- offsetof(FILE_FS_VOLUME_INFORMATION,VolumeLabel)||
        (label&&labelSize<=vol.v.VolumeLabelLength)){CloseHandle(h);return FALSE;}
    if(maxName||flags||fs){
        r=NtQueryVolumeInformationFile(h,&io,&attr,sizeof attr,FileFsAttributeInformation);
        if(!NT_SUCCESS(r)||attr.v.FileSystemNameLength>sizeof attr.bytes-offsetof(FILE_FS_ATTRIBUTE_INFORMATION,FileSystemName)||
            (fs&&fsSize<=attr.v.FileSystemNameLength)){CloseHandle(h);return FALSE;}
        if(maxName)*maxName=attr.v.MaximumComponentNameLength;
        if(flags)*flags=attr.v.FileSystemAttributes;
        if(fs){memcpy(fs,attr.v.FileSystemName,attr.v.FileSystemNameLength);fs[attr.v.FileSystemNameLength]=0;}
    }
    if(label){memcpy(label,vol.v.VolumeLabel,vol.v.VolumeLabelLength);label[vol.v.VolumeLabelLength]=0;}
    if(serial)*serial=vol.v.VolumeSerialNumber;
    CloseHandle(h);return TRUE;
}

static int produce(char *out,int size,const char *text)
{
    size_t bytes=strlen(text)+1;
    if(size==0)return (int)bytes;
    if(!out||size<0||(size_t)size<bytes){SetLastError(ERROR_INSUFFICIENT_BUFFER);return 0;}
    memcpy(out,text,bytes);return (int)bytes;
}
// These are exactly the English-US default forms used by the existing
// standalone Linux backend, for the two flags the original game calls.
int WINAPI GetTimeFormatA(DWORD locale,DWORD flags,const SYSTEMTIME *t,const char *format,char *out,int size)
{
    if(locale!=0x400||flags!=0x80000000u||format||!t||t->wHour>23||t->wMinute>59||t->wSecond>59){
        SetLastError(ERROR_INVALID_PARAMETER);return 0;
    }
    char b[20];
    snprintf(b,sizeof b,"%u:%02u:%02u %s",t->wHour%12?t->wHour%12:12,t->wMinute,t->wSecond,t->wHour<12?"AM":"PM");
    return produce(out,size,b);
}
int WINAPI GetDateFormatA(DWORD locale,DWORD flags,const SYSTEMTIME *t,const char *format,char *out,int size)
{
    if(locale!=0x400||flags!=1||format||!t||!t->wMonth||t->wMonth>12||!t->wDay||t->wDay>31){
        SetLastError(ERROR_INVALID_PARAMETER);return 0;
    }
    char b[20];snprintf(b,sizeof b,"%u/%u/%u",t->wMonth,t->wDay,t->wYear);
    return produce(out,size,b);
}

BOOL WINAPI FileTimeToDosDateTime(const FILETIME *t,WORD *date,WORD *time)
{
    SYSTEMTIME s;
    if(!t||!date||!time||!FileTimeToSystemTime(t,&s)||s.wYear<1980||s.wYear>2107)return FALSE;
    *date=(WORD)(((s.wYear-1980)<<9)|(s.wMonth<<5)|s.wDay);
    *time=(WORD)((s.wHour<<11)|(s.wMinute<<5)|(s.wSecond/2));
    return TRUE;
}

// The game supplies only US virtual-key codes and the shift state. Return
// no printable character for unmapped or extended control keys; the original
// KbdMod_TranslateKey switch then handles those keys.
int WINAPI ToAscii(UINT vk,UINT scan,const BYTE *state,WORD *out,UINT flags)
{
    (void)scan;
    if(!state||!out||flags)return 0;
    bool shift=(state[0x10]&0x80)!=0 || state[0x10]==1;
    unsigned c=0;
    if(vk>='A'&&vk<='Z')c=shift?vk:vk+32;
    else if(vk>='0'&&vk<='9')c=shift?")!@#$%^&*("[vk-'0']:vk;
    else if(vk>=0x60&&vk<=0x6f)c=(unsigned char)"0123456789*+\0-./"[vk-0x60];
    else switch(vk){
    case 0x08:case 0x09:case 0x0d:case 0x1b:case 0x20:c=vk;break;
    case 0xba:c=shift?':':';';break;
    case 0xbb:c=shift?'+':'=';break;
    case 0xbc:c=shift?'<':',';break;
    case 0xbd:c=shift?'_':'-';break;
    case 0xbe:c=shift?'>':'.';break;
    case 0xbf:c=shift?'?':'/';break;
    case 0xc0:c=shift?'~':'`';break;
    case 0xdb:c=shift?'{':'[';break;
    case 0xdc:c=shift?'|':'\\';break;
    case 0xdd:c=shift?'}':']';break;
    case 0xde:c=shift?'"':'\'';break;
    default:break;
    }
    if(!c)return 0;
    *out=(WORD)c;return 1;
}
#endif
