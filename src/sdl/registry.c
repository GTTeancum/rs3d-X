// RE_SDL: the registry, as the text file rogue_re.ini in the game's folder. A section for each key, with lines
//
//   name = type "text"        the bytes of a string, its final 0 included
//   name = type 01 02 ...     anything else, in hexadecimal
//
// type is the registry's (1 string, 4 number); the game stores its strings as type 4 too. Keys always exist.
// On Windows the first start, without the file, takes over what the real registry has.
#define RE_REAL_REGISTRY
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef NXDK
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/storage.h"
#define strcasecmp _stricmp
#else
#include <SDL3/SDL.h>
#endif

#include "re/hook.h"
#include "sdl/registry.h"

#ifdef NXDK
// Game files may reside on a read-only disc. Registry data is title-local on E:.
#ifndef RS3D_REGISTRY_PATH
#define RS3D_REGISTRY_PATH "E:\\rs3d-x-settings.ini"
#endif
#define INI RS3D_REGISTRY_PATH
#else
#define INI "rogue_re.ini"
#endif

typedef struct Value { struct Value* next; char *key, * name; DWORD type, size; BYTE* data; } Value;
static Value* s_values;
#ifdef NXDK
static volatile LONG s_lock;
static void lock(void){while(InterlockedCompareExchange(&s_lock,1,0)!=0)Sleep(1);}
static void unlock(void){InterlockedExchange(&s_lock,0);}
#else
static SDL_SpinLock s_lock;
static void lock(void){SDL_LockSpinlock(&s_lock);}
static void unlock(void){SDL_UnlockSpinlock(&s_lock);}
#endif

static Value** Find(const char* key, const char* name)
{
    Value** v = &s_values;
    while (*v && (strcasecmp((*v)->key, key) != 0 || strcasecmp((*v)->name, name) != 0))
        v = &(*v)->next;
    return v;
}

static bool Put(const char* key, const char* name, DWORD type, const void* data, DWORD size)
{
    Value** at = Find(key, name);
    if (size == UINT32_MAX || (size && !data)) return false;
    BYTE* copy = malloc((size_t)size + 1);
    if (!copy) return false;
    if (size) memcpy(copy, data, size);
    if (!*at) {
        Value *v = calloc(1, sizeof *v);
        if (!v) { free(copy); return false; }
        v->key = strdup(key); v->name = strdup(name);
        if (!v->key || !v->name) {
            free(v->key); free(v->name); free(v); free(copy); return false;
        }
        *at = v;
    }
    Value* v = *at;
    free(v->data);
    v->data = copy;
    v->size = size;
    v->type = type;
    return true;
}

static bool Save(void);

static const char s_gameKey[] = "HKEY_LOCAL_MACHINE\\Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0";

#if defined(_WIN32) && !defined(NXDK)
static void ImportKey(HKEY root, const char* path, const char* key)   // path: below root; key: the name of the section
{
    HKEY h;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &h) != ERROR_SUCCESS)
        return;
    char name[256];
    static BYTE data[4096];
    for (DWORD i = 0;; i++) {
        DWORD nameLen = sizeof name, type, size = sizeof data;
        const LSTATUS r = RegEnumValueA(h, i, name, &nameLen, NULL, &type, data, &size);
        if (r == ERROR_MORE_DATA)
            continue;
        if (r != ERROR_SUCCESS)
            break;
        if (name[0])
            Put(key, name, type, data, size);
    }
    RegCloseKey(h);
}
#endif

static void Load(void)   // s_lock held
{
    static int loaded;
    if (loaded)
        return;
    loaded = 1;
    // What the installer writes.
    static const char* const installed[][2] = {
#ifdef NXDK
        {"Install Path", "D:\\"}, {"Source Dir", "D:\\"}, {"Source Path", "D:\\"}, {"CD Path", "D:\\"},
#elif !defined(_WIN32)   // the paths of src/linux/files.c
        {"Install Path", "C:\\Rogue"}, {"Source Dir", "D:\\"}, {"Source Path", "D:\\"}, {"CD Path", "D:\\"},
#endif
        {"3DSetup", "TRUE"}, {"SoundCard", "TRUE"},
    };
    for (size_t i = 0; i < sizeof installed / sizeof *installed; i++)
        Put(s_gameKey, installed[i][0], REG_SZ, installed[i][1], (DWORD)strlen(installed[i][1]) + 1);

#ifdef NXDK
    if (!xbox_MountWritable()) {
        re_Log("settings: Xbox data partition unavailable");
        return;
    }
#endif
    FILE* f = fopen(INI, "r");
#if defined(_WIN32) && !defined(NXDK)
    if (!f) {
        ImportKey(HKEY_LOCAL_MACHINE, strchr(s_gameKey, '\\') + 1, s_gameKey);
        ImportKey(HKEY_CURRENT_USER, RE_OPTIONS_KEY, "HKEY_CURRENT_USER\\" RE_OPTIONS_KEY);
        Save();
        return;
    }
#endif
    static char line[65536], section[512];
    static BYTE data[32768];
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char* eq;
        if (line[0] == '[' && strrchr(line, ']')) {
            *strrchr(line, ']') = 0;
            snprintf(section, sizeof section, "%s", line + 1);
        } else if ((eq = strstr(line, " = ")) != NULL) {
            *eq = 0;
            char* p = eq + 3;
            const DWORD type = strtoul(p, &p, 10);
            DWORD n = 0;
            while (*p == ' ')
                p++;
            if (*p == '"') {
                char* end = strrchr(p + 1, '"');
                if (end)
                    *end = 0;
                int bytes = snprintf((char*)data, sizeof data, "%s", p + 1);
                if (bytes < 0 || (size_t)bytes >= sizeof data) continue;
                n = (DWORD)bytes + 1;
            } else {
                for (char* end; n < sizeof data; n++, p = end) {
                    const unsigned long v = strtoul(p, &end, 16);
                    if (end == p)
                        break;
                    data[n] = (BYTE)v;
                }
            }
            Put(section, line, type, data, n);
        }
    }
    if (f)
        fclose(f);
}

// Replaces the file `to`, on Windows too. (On Android SDL takes a relative path from another folder than the current one.)
static int Replace(const char* from, const char* to)
{
#ifdef NXDK
    // Same-volume replace, using the actual kernel FileRenameInformation.
    // Unlike MoveFileA this explicitly permits replacing the existing file.
    ANSI_STRING path;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK io;
    HANDLE h;
    RtlInitAnsiString(&path,from);
    InitializeObjectAttributes(&oa,&path,OBJ_CASE_INSENSITIVE,ObDosDevicesDirectory(),NULL);
    NTSTATUS status=NtOpenFile(&h,DELETE|SYNCHRONIZE,&oa,&io,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        FILE_SYNCHRONOUS_IO_NONALERT);
    if(!NT_SUCCESS(status))return false;
    FILE_RENAME_INFORMATION rename={.ReplaceIfExists=TRUE,.RootDirectory=ObDosDevicesDirectory()};
    RtlInitAnsiString(&rename.FileName,to);
    status=NtSetInformationFile(h,&io,&rename,sizeof rename,FileRenameInformation);
    NtClose(h);
    return NT_SUCCESS(status);
#elif defined(_WIN32)
    return SDL_RenamePath(from, to);
#else
    return rename(from, to) == 0;
#endif
}

static bool Save(void)
{
#ifdef NXDK
    if (!xbox_MountWritable()) return false;
#endif
    FILE* f = fopen(INI ".new", "w");
    if (!f) {
        re_Log("settings: cannot write " INI);
        return false;
    }
    // values of one key together: for each key, at its first value
    for (Value* a = s_values; a; a = a->next) {
        int first = 1;
        for (Value* b = s_values; b != a; b = b->next)
            first &= strcasecmp(a->key, b->key) != 0;
        for (Value* v = a; first && v; v = v->next) {
            if (strcasecmp(a->key, v->key) != 0)
                continue;
            if (v == a)
                fprintf(f, "%s[%s]\n", ftell(f) ? "\n" : "", a->key);
            fprintf(f, "%s = %lu", v->name, v->type);
            int text = v->size > 1 && v->data[v->size - 1] == 0;
            for (DWORD i = 0; i + 1 < v->size; i++)
                text &= isprint(v->data[i]) != 0;
            if (text)
                fprintf(f, " \"%s\"", (char*)v->data);
            else
                for (DWORD i = 0; i < v->size; i++)
                    fprintf(f, " %02x", v->data[i]);
            fputc('\n', f);
        }
    }
    int failed = ferror(f);
    if (fclose(f) != 0 || failed || !Replace(INI ".new", INI)) {
        re_Log("settings: cannot write " INI);
        return false;
    }
    return true;
}

// A key is its path.
static const char* PathOf(HKEY key)
{
    return key == HKEY_LOCAL_MACHINE ? "HKEY_LOCAL_MACHINE" : key == HKEY_CURRENT_USER ? "HKEY_CURRENT_USER" : (const char*)key;
}

LSTATUS WINAPI plat_RegOpenKeyExA(HKEY parent, const char* name, DWORD options, DWORD access, HKEY* out)
{
    (void)options, (void)access;
    if (!parent || !name || !out) return ERROR_INVALID_PARAMETER;
    const char* p = PathOf(parent);
    char* path = malloc(strlen(p) + strlen(name) + 2);
    if (!path) return ERROR_OUTOFMEMORY;
    sprintf(path, "%s\\%s", p, name);
    *out = (HKEY)path;
    return ERROR_SUCCESS;
}

LSTATUS WINAPI plat_RegCreateKeyExA(HKEY parent, const char* name, DWORD reserved, char* cls, DWORD options, DWORD access,
                                    void* security, HKEY* out, DWORD* disposition)
{
    (void)reserved, (void)cls, (void)security;
    if (disposition)
        *disposition = 2;   // it existed
    return plat_RegOpenKeyExA(parent, name, options, access, out);
}

LSTATUS WINAPI plat_RegCloseKey(HKEY key)
{
    if (!key) return ERROR_INVALID_HANDLE;
    if (key != HKEY_LOCAL_MACHINE && key != HKEY_CURRENT_USER) free(key);
    return ERROR_SUCCESS;
}

LSTATUS WINAPI plat_RegQueryValueExA(HKEY key, const char* name, DWORD* reserved, DWORD* type, BYTE* data, DWORD* size)
{
    (void)reserved;
    if (!key || !name || !size) return ERROR_INVALID_PARAMETER;
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    lock();
    Load();
    const Value* v = *Find(PathOf(key), name);
    if (v) {
        if (type)
            *type = v->type;
        r = data && *size < v->size ? 234 /* ERROR_MORE_DATA */ : ERROR_SUCCESS;
        if (data && r == ERROR_SUCCESS)
            memcpy(data, v->data, v->size);
        if (size)
            *size = v->size;
    }
    unlock();
    return r;
}

LSTATUS WINAPI plat_RegSetValueExA(HKEY key, const char* name, DWORD reserved, DWORD type, const BYTE* data, DWORD size)
{
    (void)reserved;
    if (!key || !name || (size && !data) || size > 32768 ||
        strchr(name,'\n') || strchr(name,'\r') || strstr(name," = ")) return ERROR_INVALID_PARAMETER;
    lock();
    Load();
    Value **at = Find(PathOf(key),name);
    Value *old = *at;
    // Retain the old value until durable replacement succeeds.
    if (old) *at = old->next;
    if (!Put(PathOf(key),name,type,data,size)) {
        if (old) { old->next=*at; *at=old; }
        unlock(); return ERROR_OUTOFMEMORY;
    }
    bool saved=Save();
    if (!saved) {
        Value **fresh=Find(PathOf(key),name);Value *v=*fresh;
        *fresh=v->next;free(v->key);free(v->name);free(v->data);free(v);
        if (old) { old->next=*at; *at=old; }
    } else if (old) {
        free(old->key);free(old->name);free(old->data);free(old);
    }
    unlock();
    return saved ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

LSTATUS WINAPI plat_RegDeleteValueA(HKEY key, const char* name)
{
    if (!key || !name) return ERROR_INVALID_PARAMETER;
    lock();
    Load();
    Value** at = Find(PathOf(key), name);
    Value* v = *at;
    LSTATUS ret=ERROR_FILE_NOT_FOUND;
    if (v) {
        *at = v->next;
        if (Save()) { free(v->key);free(v->name);free(v->data);free(v);ret=ERROR_SUCCESS; }
        else { *at=v;ret=ERROR_WRITE_FAULT; }
    }
    unlock();
    return ret;
}
