// Native Linux build: what the files of src/linux share. They provide the Windows functions that the game's source calls
// (include/windows.h), its C library functions with MSVC behaviour, DirectInput and DirectSound, all over SDL3 and POSIX.
#pragma once
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "re/hook.h"

// Every other file of src has its own idea of these, see types/.
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef int64_t s64;
typedef uint64_t u64;
typedef float f32;

void linux_SetFpu(void);                          // a thread's x87 as Windows sets it: 53 bits
uint64_t linux_Ms(void);                          // since an arbitrary point in time

// The game's clock. RE_FAST=SECONDS (tests) lets it run so fast that every frame drawn counts as 1/60 s, however quickly the
// computer draws them, and ends the game after that many of its seconds. All clocks and waits here follow it, so also the sound.
uint64_t linux_Ns(void);
int linux_Fast(void);
void linux_FastFrame(void);                       // after each frame
void linux_FilePath(char* out, const char* path); // Windows path -> a path here; out has room for LINUX_PATH
enum { LINUX_PATH = 1024 };
extern const char* linux_cdDir;                   // the folder that is D:\, or NULL: the game's own
void linux_SetCommandLine(const char* line);

// kernel.c: handles
HANDLE linux_NewFile(int fd);
int linux_Fd(HANDLE h);                           // -1: not a file

// window.c: what input.c reads
extern volatile u8 linux_keys[256];               // by DirectInput key code, 0x80 = down
extern volatile u8 linux_mouseButtons[4];
void linux_TakeMouse(s32* x, s32* y, s32* wheel); // moved since the last call
