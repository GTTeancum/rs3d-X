// RE_SDL: the registry functions that the game uses, over rogue_re.ini (registry.c). Include it after windows.h.
// The names must differ from those of Windows, which the same program links.
#pragma once
#define RE_OPTIONS_KEY "Software\\Rogue Squadron RE"   // below HKEY_CURRENT_USER: pc/option_pages.c
#if defined(RE_SDL) || defined(NXDK)
#ifdef NXDK
// The Xbox has no Windows registry; preserve game-facing 32-bit handle ABI.
typedef void *HKEY;
typedef LONG LSTATUS;
#define HKEY_CURRENT_USER ((HKEY)(uintptr_t)0x80000001u)
#define HKEY_LOCAL_MACHINE ((HKEY)(uintptr_t)0x80000002u)
#define KEY_QUERY_VALUE 1u
#define KEY_SET_VALUE 2u
#define KEY_READ 0x20019u
#define KEY_ALL_ACCESS 0xf003fu
#ifndef REG_SZ
#define REG_SZ 1u
#define REG_DWORD 4u
#endif
#endif
LSTATUS WINAPI plat_RegOpenKeyExA(HKEY parent, const char* name, DWORD options, DWORD access, HKEY* out);
LSTATUS WINAPI plat_RegCreateKeyExA(HKEY parent, const char* name, DWORD reserved, char* cls, DWORD options, DWORD access,
                                    void* security, HKEY* out, DWORD* disposition);
LSTATUS WINAPI plat_RegQueryValueExA(HKEY key, const char* name, DWORD* reserved, DWORD* type, BYTE* data, DWORD* size);
LSTATUS WINAPI plat_RegSetValueExA(HKEY key, const char* name, DWORD reserved, DWORD type, const BYTE* data, DWORD size);
LSTATUS WINAPI plat_RegDeleteValueA(HKEY key, const char* name);
LSTATUS WINAPI plat_RegCloseKey(HKEY key);
#ifndef RE_REAL_REGISTRY
#define RegOpenKeyExA plat_RegOpenKeyExA
#define RegCreateKeyExA plat_RegCreateKeyExA
#define RegQueryValueExA plat_RegQueryValueExA
#define RegSetValueExA plat_RegSetValueExA
#define RegDeleteValueA plat_RegDeleteValueA
#define RegCloseKey plat_RegCloseKey
#endif
#endif
