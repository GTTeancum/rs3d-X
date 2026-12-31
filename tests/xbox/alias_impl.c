// Synthetic calling-convention fixtures; no original game data.
#include "re/hook.h"

static int __cdecl fixture_cdecl(int x) { return x + 1; }
static int __stdcall fixture_stdcall(int x) { return x + 2; }
static int __fastcall fixture_fastcall(int x, int y) { return x + y + 3; }
static int __thiscall fixture_thiscall(int *self, int x) { return *self + x + 4; }

RE_HOOK(0x00001000, fixture_cdecl);
RE_HOOK(0x00002000, fixture_stdcall);
RE_HOOK(0x00003000, fixture_fastcall);
RE_HOOK(0x00004000, fixture_thiscall);
