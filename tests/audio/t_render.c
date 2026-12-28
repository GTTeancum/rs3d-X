// Renders the effects, songs and speech of the game through the whole MusyX code of a build, without a sound card (run_render.sh).
// usage: t_render SOUND_DIR OUT_DIR    (RATE, 22050 by default)
#include <windows.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "musyx/types.h"

s32 __fastcall sndInit(u32 rate, u8 voices, u8 music, u8 sfx, u8 flags, u16 p, u32 p2, void* hwnd);
uint8_t __fastcall sndPushGroup(void* proj, uint16_t id, void* samp, void* sdir, void* pool);
uint8_t __cdecl sndPopGroup(void);
u32 __fastcall sndFXStart(u16 id, u8 vol, u8 pan);
u32 __fastcall sndFXKeyOff(u32 vid);
u32 __fastcall sndFXDoppler(u32 vid, u16 d);
u32 __fastcall sndSeqPlay(u16 group, u16 song, void* data, void* para);
void __cdecl sndSilence(void);
void __cdecl streamFixGuards(void); void __cdecl seqHandle(void); void __cdecl synthHandle(void); void __cdecl streamHandle(void);
void __fastcall hwdMix(void* v, u32 n, s16* out);
u8 __stdcall gsys_InitMemory(u32 budget);
void __fastcall sndMasterVolume(u8 vol, u16 timeMs, u8 music, u8 fx);
void __fastcall sndVolume(u8 vol, u16 timeMs, u8 group);
RE_VAR(0x006E1984, HANDLE, g_dsReentryGuard);
RE_VAR(0x007C2640, SAL_FPU_VOICE[64], g_salFpuCtx);
typedef struct AudioSongName { int songId; const char* name; } AudioSongName;
RE_VAR(0x005F4E50, AudioSongName[97], g_songNameTable);
#define g_hwChunkFrames RE_GLOBAL(0x007CCBCC, u32)

void __cdecl s3dHandle(void); void __cdecl SpeechPlayer_CreateLock(void); void __cdecl SpeechPlayer_TimerTick(void);
u8 __fastcall SpeechPlayer_SetBank(u8* bank, u32 unused);
u8 __fastcall SpeechPlayer_Stop(s32 id);
s32 __fastcall SpeechPlayer_Play(u32 index, u32 rate, u8 prio, u8 vol, u8 pan, u8 span, u8 auxVol);
#define g_speechActive RE_GLOBAL(0x00702AED, u8)
#define g_speechBankCount RE_GLOBAL(0x007DF130, u32)
#define DC RE_ARRAY(0x007C1750, int32_t)     // g_salDeclick
static int s_ticks;
static const char *s_dir, *s_out;
static void* Load(const char* name)
{
    char p[600]; snprintf(p, sizeof p, "%s/%s", s_dir, name);
    FILE* f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    char* d = calloc(1, (size_t)n + 64); fread(d, 1, (size_t)n, f); fclose(f); return d;
}
static s16 s_buf[4096 * 2];
static void Render(FILE* f, int rate, double seconds)
{
    for (long n = (long)(rate * seconds); n > 0; n -= g_hwChunkFrames) {
        if ((s_ticks = (s_ticks + 1) % 7) == 0) { s3dHandle(); if (g_speechActive) SpeechPlayer_TimerTick(); }
        streamFixGuards(); seqHandle(); synthHandle();
        hwdMix(g_salFpuCtx, g_hwChunkFrames, s_buf);
        streamHandle();
        if (f) fwrite(s_buf, 4, g_hwChunkFrames, f);
    }
}
static FILE* Out(const char* kind, int a, int b) { char p[600]; snprintf(p, sizeof p, "%s/%s_%02x_%04x.raw", s_out, kind, a, b); return fopen(p, "wb"); }

int main(int argc, char** argv)
{
    s_dir = argv[1], s_out = argv[2];
    const int rate = getenv("RATE") ? atoi(getenv("RATE")) : 22050;
    const u32 quality = getenv("QUALITY") ? (u32)atoi(getenv("QUALITY")) : 0;
    setenv("SDL_AUDIO_DRIVER", "dummy", 1);
    gsys_InitMemory(0x4000000);
    printf("init %d\n", (int)sndInit((u32)rate, 0x14, 0x10, 7, 1, 1, quality, NULL));
    WaitForSingleObject(g_dsReentryGuard, INFINITE);     // the mixing thread stays out from now on
    Sleep(60);
    sndMasterVolume(127, 0, 1, 1); sndVolume(127, 0, 0xff);
    u8 *proj = Load("proj_SND"), *samp = Load("samp_SND"), *sdir = Load("sdir_SND"), *pool = Load("pool_SND");
    int fx = 0, songs = 0;
    for (u8* g = proj; *(s32*)g != -1; g += *(s32*)g) {
        const u16 id = *(u16*)(g + 4), type = *(u16*)(g + 6);
        sndPushGroup(proj, id, samp, sdir, pool);
        if (type == 1) {
            u16* tab = (u16*)(g + 8 + *(u32*)(g + 28));
            for (int i = 0; i < tab[0]; i++) {
                const u16 fxId = *(u16*)((u8*)tab + 4 + i * 12);
                u32 v = sndFXStart(fxId, 100, 64);
                FILE* f = Out("fx", id, fxId);
                Render(f, rate, 1); sndFXDoppler(v, 0x2800); Render(f, rate, 0.5); sndFXKeyOff(v); Render(f, rate, 0.5);
                sndSilence(); Render(NULL, rate, 0.3); fclose(f); fx++;
            }
        } else
            for (int n = 0; g_songNameTable[n].songId != -1; n++) {
                char name[80]; snprintf(name, sizeof name, "%s_SNG", g_songNameTable[n].name);
                void* data = Load(name); if (!data) continue;
                u32 s = sndSeqPlay(id, (u16)g_songNameTable[n].songId, data, NULL);
                if (s == 0xffffffff) continue;
                FILE* f = Out("song", id, g_songNameTable[n].songId);
                Render(f, rate, 12); sndSilence(); Render(NULL, rate, 0.5); fclose(f); songs++;
            }
        sndPopGroup();
    }
    // many effects at once: the values that cut-off sounds leave behind must not add up
    const int count = 60;
    for (u8* g = proj; *(s32*)g != -1; g += *(s32*)g) {
        const u16 id = *(u16*)(g + 4), type = *(u16*)(g + 6);
        if (type != 1) continue;
        sndPushGroup(proj, id, samp, sdir, pool);
        u16* tab = (u16*)(g + 8 + *(u32*)(g + 28));
        FILE* f = Out("burst", id, count);
        int peak = 0, dcPeak = 0, stuck = 0;
        for (int i = 0; i < count * 3; i++) {
            if (i < count) sndFXStart(*(u16*)((u8*)tab + 4 + (i * 7 % tab[0]) * 12), 127, (u8)(i * 13 % 128));
            Render(f, rate, 0.015);
            for (u32 k = 0; k < g_hwChunkFrames * 2; k++) if (abs(s_buf[k]) > peak) peak = abs(s_buf[k]);
            for (int b = 0; b < 4; b++) if (abs(DC[b]) > dcPeak) dcPeak = abs(DC[b]);
        }
        sndSilence(); Render(f, rate, 1.5);
        for (int b = 0; b < 4; b++) if (abs(DC[b]) > stuck) stuck = abs(DC[b]);
        printf("group %02x: %3d effects, peak %5d, largest leftover %6d, after 1.5 s %d\n", id, tab[0], peak, dcPeak, stuck);
        fclose(f); sndPopGroup();
    }
    u8* bank = Load("../speech");
    int lines = 0;
    SpeechPlayer_CreateLock(); g_speechActive = 1; SpeechPlayer_SetBank(bank, 0);
    for (u32 i = 0; i < g_speechBankCount; i += 9, lines++) {
        s32 id = SpeechPlayer_Play(i, 0, 100, 127, 64, 0, 0);
        FILE* f = Out("speech", 0, (int)i); Render(f, rate, 6); fclose(f);
        SpeechPlayer_Stop(id); Render(NULL, rate, 1);
    }
    printf("%d effects, %d songs, %d lines, chunk %u\n", fx, songs, lines, g_hwChunkFrames);
    fflush(stdout);
    _exit(0);
}
