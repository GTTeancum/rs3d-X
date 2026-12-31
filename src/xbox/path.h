#pragma once
#if defined(NXDK)
#include <windows.h>
#include <stdio.h>
#include <stdbool.h>
// The SDK maps the running title's directory to D:. Win32 relative names
// need explicit drive ownership; preserve absolute console paths.
bool xbox_Path(const char *in,char out[MAX_PATH]);
FILE *xbox_fopen(const char *path,const char *mode);
int xbox_remove(const char *path);
int xbox_rename(const char *from,const char *to);
int xbox_mkdir(const char *path);
HANDLE xbox_CreateFileA(LPCSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE templ);
HANDLE xbox_FindFirstFileA(LPCSTR path,LPWIN32_FIND_DATAA out);
DWORD xbox_GetFileAttributesA(LPCSTR path);
#ifndef RS3D_PATH_IMPL
#define CreateFileA xbox_CreateFileA
#define FindFirstFileA xbox_FindFirstFileA
#define GetFileAttributesA xbox_GetFileAttributesA
#endif
#endif
