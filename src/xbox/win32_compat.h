#pragma once
#if defined(NXDK)
#include <windows.h>

// NXDK exports an ANSI CreateSemaphore without the Windows A suffix.
// Preserve its real object/name/count behavior; do not impersonate success.
#define CreateSemaphoreA CreateSemaphore
#endif

#if defined(NXDK)
#include <stddef.h>
#ifndef DRIVE_UNKNOWN
#define DRIVE_UNKNOWN 0u
#define DRIVE_NO_ROOT_DIR 1u
#define DRIVE_REMOVABLE 2u
#define DRIVE_FIXED 3u
#define DRIVE_REMOTE 4u
#define DRIVE_CDROM 5u
#endif
typedef struct MEMORYSTATUS {
    DWORD dwLength,dwMemoryLoad;
    size_t dwTotalPhys,dwAvailPhys,dwTotalPageFile,dwAvailPageFile,dwTotalVirtual,dwAvailVirtual;
} MEMORYSTATUS;
void WINAPI GlobalMemoryStatus(MEMORYSTATUS *ms);
UINT WINAPI GetDriveTypeA(const char *root);
BOOL WINAPI GetVolumeInformationA(const char *root,char *label,DWORD labelSize,DWORD *serial,
                                 DWORD *maxName,DWORD *flags,char *fs,DWORD fsSize);
int WINAPI GetTimeFormatA(DWORD locale,DWORD flags,const SYSTEMTIME *t,const char *format,char *out,int size);
int WINAPI GetDateFormatA(DWORD locale,DWORD flags,const SYSTEMTIME *t,const char *format,char *out,int size);
BOOL WINAPI FileTimeToDosDateTime(const FILETIME *t,WORD *date,WORD *time);
int WINAPI ToAscii(UINT vk,UINT scan,const BYTE *state,WORD *out,UINT flags);
#define lstrcmpiA _stricmp
#endif
