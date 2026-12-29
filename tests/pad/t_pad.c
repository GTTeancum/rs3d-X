// Gyro steering, rumble and their settings, with SDL's virtual pads in place of real ones: no window, no game data except the
// joystick page (argv[1]). It starts as under Steam: one pad of Steam's without a gyro, and the real one, which Steam hides.
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <SDL3/SDL.h>
#include "re/hook.h"
#include "gsys/input.h"
#include "main/game.h"
#include "main/game_flags.h"
#include "pc/option_pages.h"
#include "re/globals.h"
#include "sdl/gyro.h"
#include "sdl/input.h"
#include "Libs/insane/source/FILE/file.h"

void* option_PatchView(const char* name, void* f, StdFileVtbl* io);
FilioCoreVtbl* option_PageFile(void* f);
void gyro_FromScreen(const float in[3], int naturalLandscape, int flipped, float out[3]);

#ifndef PHONE_PAGE
#define PHONE_PAGE 0           // 1: the page as Android has it
#endif

static int s_bad;
static void Check(int ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "BAD ", what); s_bad |= !ok; }

static unsigned s_low, s_high;
static bool SDLCALL Rumble(void* user, Uint16 low, Uint16 high) { (void)user; if (low > s_low) s_low = low; if (high > s_high) s_high = high; return true; }
static bool SDLCALL Sensors(void* user, bool on) { (void)user, (void)on; return true; }

static SDL_JoystickID Pad(const char* name, Uint16 vendor, Uint16 product, int gyro)
{
    const SDL_VirtualJoystickSensorDesc sensor = {SDL_SENSOR_GYRO, 250.0f};
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_LEFT_PADDLE2 + 1;
    d.name = name;
    d.vendor_id = vendor;
    d.product_id = product;
    if (gyro) {
        d.nsensors = 1;
        d.sensors = &sensor;
        d.SetSensorsEnabled = Sensors;
    } else {
        d.Rumble = Rumble;
    }
    return SDL_AttachVirtualJoystick(&d);
}

static uint32_t s_found[8];
static int s_count;
static s32 __stdcall Found(u8* instance, void* ref) { (void)ref; memcpy(&s_found[s_count++], ((DiDeviceInstance*)instance)->guidInstance, 4); return 1; }

static SDL_Joystick* s_real;
static void* s_device;
typedef s32(__stdcall* Fn1)(void*);
typedef s32(__stdcall* Fn2)(void*, void*);
typedef s32(__stdcall* FnCreate)(void*, void*, void*, void*);
typedef s32(__stdcall* FnEnum)(void*, u32, void*, void*, u32);
#define METHOD(object, n) ((*(void***)(object))[n])

// Turns the pad at a rate (degrees a second: tilt back, left like a tray, left like a wheel) for a time; how far the ship turned.
static void Turn(float x, float y, float z, float seconds, float max, float out[2], float* fastest)
{
    const float d[3] = {x / 57.29578f, y / 57.29578f, z / 57.29578f}, none[3] = {0, 0, 0};
    out[0] = out[1] = *fastest = 0;
    const int moving = (int)(seconds * 60 + 0.5f);
    for (int i = 0; i < moving + 60; i++) {
        SDL_SendJoystickVirtualSensorData(s_real, SDL_SENSOR_GYRO, SDL_GetTicksNS(), i < moving ? d : none, 3);
        ((Fn1)METHOD(s_device, 25))(s_device);        // Poll
        gyro_Poll(s_device);
        float t, p;
        gyro_Steer(1 / 60.0f, max, max, &t, &p);
        out[0] += t / 60;
        out[1] += p / 60;
        *fastest = fmaxf(*fastest, fmaxf(fabsf(t), fabsf(p)));
    }
}
static int Near(float a, float b, float d) { return fabsf(a - b) <= d; }

// ---- the page ----
static char* s_text;
static s32 s_size, s_pos;
static s32 Read_(void* f, void* b, s32 n) { (void)f; n = n > s_size - s_pos ? s_size - s_pos : n; memcpy(b, s_text + s_pos, (size_t)n); s_pos += n; return n; }
static s32 Length_(void* f) { (void)f; return s_size; }
static void Seek_(void* f, s32 o, s32 w) { (void)f, (void)w; s_pos = o; }
static void Close_(void* f) { (void)f; }

static void Page(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) { printf("--   the joystick page is not there: %s\n", path); return; }
    s_text = malloc(1 << 20);
    s_size = (s32)fread(s_text, 1, 1 << 20, f);
    fclose(f);
    StdFileVtbl io = {0};
    io.Read = Read_, io.Length = Length_, io.Seek = Seek_, io.Close = Close_;
    void* page = option_PatchView("joystick_P.slb", s_text, &io);
    Check(page != s_text, "the page's changes fit");
    if (page == s_text)
        return;
    char* t = calloc(1, 2 << 20);
    ((s32(__cdecl*)(void*, void*, s32))option_PageFile(page)->Read)(page, t, (2 << 20) - 1);
    int objects = 0, listed = 0, count = 0;
    for (char* p = t; (p = strstr(p, "\t\tOBJECT ")); p++) objects++;
    char* p = strstr(t, "\tOBJLIST ");
    sscanf(p, " OBJLIST %d", &listed);
    printf("     %d objects, %d said\n", objects, listed);
    Check(objects == listed, "as many objects as the page says");
    // the keyboard navigation: every button has a name, a place in the order (which goes round once) and four neighbours
    int next[64], names = 0;
    p = strstr(t, "long NUM_NAV_BUTTONS = ");
    sscanf(p, "long NUM_NAV_BUTTONS = %d", &count);
    p = strstr(t, "1,2,3,4,5,6,7,8,9,10,35,");
    for (int i = 0; i < count; i++) { next[i] = (int)strtol(p, &p, 10); if (*p == ',') p++; }
    Check(*p == '}', "the order has all buttons");
    int at = 0, round = 0;
    do { at = next[at]; round++; } while (at != 0 && round < 100);
    Check(round == count || round == count - 1, "the order goes round once");
    int bad = 0;
    for (int i = 0; i < count; i++) {
        char key[40]; int n[4];
        snprintf(key, sizeof key, "long nav_move_%d[4] = {", i);
        char* q = strstr(t, key);
        if (!q || sscanf(q + strlen(key), "%d,%d,%d,%d", &n[0], &n[1], &n[2], &n[3]) != 4) { bad++; printf("     button %d has none\n", i); continue; }
        for (int k = 0; k < 4; k++) if (n[k] != 127 && (n[k] < 0 || n[k] >= count)) {     bad++; printf("     button %d has %d for a neighbour\n", i, n[k]); }
    }
    Check(!bad, "every button has its neighbours");
    names += strstr(t, "\"joybox_27\"") && strstr(t, PHONE_PAGE ? "\"joybox_27\"\n   };" : "\"joybox_28\"\n   };");
    Check(names == 1, "the new boxes are in the list of buttons");
}

u8 __cdecl Profile_Load(s32 index, const char* path);
u8 __cdecl Profile_Save(s32 index, const char* path);
void Settings_ApplyForceFeedback(void);

int main(int argc, char** argv)
{
    setenv("SDL_GAMECONTROLLER_IGNORE_DEVICES", "0x1111/0x2222,0x054c/0x0ce6", 1);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    DWORD v = GYRO_LOW;
    option_Save("Gyro", REG_DWORD, &v, sizeof v);
    void* input = sdl_JoystickInput();
    Check(SDL_GetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES)[0] == 0, "Steam's list is taken back");
    const SDL_JoystickID steam = Pad("Steam's", 0x28de, 0x11ff, 0), real = Pad("Real", 0x054c, 0x0ce6, 1);
    s_real = SDL_OpenJoystick(real);
    ((FnEnum)METHOD(input, 4))(input, 4, (void*)Found, NULL, 1);
    Check(s_count == 1 && s_found[0] == steam, "the game sees Steam's pad only");
    ((FnCreate)METHOD(input, 3))(input, s_found, &s_device, NULL);

    u32 caps[11] = {44};
    ((Fn2)METHOD(s_device, 3))(s_device, caps);
    Check((caps[1] & 0x100) != 0, "a pad that rumbles says so to the game");
    g_FFDisabled = 0;
    sdl_FFPlay(18, -1, -1);
    ((Fn1)METHOD(s_device, 25))(s_device);        // Poll
    Check(s_low == 65535 && s_high == 65535, "an explosion reaches both motors");
    sdl_FFStopAll();
    s_low = s_high = 0;
    g_FFDisabled = 1;
    sdl_FFPlay(18, -1, -1);
    Check(s_low == 0 && s_high == 0, "none with force feedback off");

    float ship[2], fastest;
    g_LoopMode = LOOPMODE_PLAY;
    Turn(0, 0, 0, 0.5f, 100, ship, &fastest);
    Check(fastest == 0, "a still pad does nothing");
    Turn(0.4f, -0.4f, 0, 2, 100, ship, &fastest);
    Check(fastest == 0, "nor the little that a still one reads");
    Turn(0, -30, 0, 1, 100, ship, &fastest);
    printf("     30 degrees right: %.2f right, %.2f up\n", ship[0], ship[1]);
    Check(Near(ship[0], 29.4f, 0.3f) && ship[1] == 0, "low: as far as the pad, to the right");
    Turn(0, 0, 20, 1, 100, ship, &fastest);
    Check(Near(ship[0], -19.4f, 0.3f), "like a wheel, to the left");
    Turn(20, 0, 0, 1, 100, ship, &fastest);
    Check(Near(ship[1], 19.4f, 0.3f) && ship[0] == 0, "tilted back: nose up");
    Turn(3, 0, 0, 1, 100, ship, &fastest);
    Check(ship[1] > 2.2f, "slow movements arrive");
    gyro_Next(0); gyro_Next(0);
    Turn(20, 0, 0, 1, 100, ship, &fastest);
    Check(gyro_Strength() == GYRO_HIGH && Near(ship[1], 3 * 20 - 0.6f, 0.6f), "high: three times as far");
    Turn(0, -300, 0, 0.5f, 80, ship, &fastest);
    printf("     a flick: %.1f degrees at most %.1f a second\n", ship[0], fastest);
    Check(fastest <= 80.001f && ship[0] > 40 && ship[0] < 65, "never faster than the stick");
    g_LoopMode = LOOPMODE_PAUSED;
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(fastest == 0, "not while paused");
    g_LoopMode = LOOPMODE_PLAY;
    gyro_Next(1);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(gyro_When() == GYRO_PADDLE && fastest == 0, "paddle: not without one");
    SDL_SetJoystickVirtualButton(s_real, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, true);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(fastest > 0, "paddle: with one of the real pad");
    gyro_Next(1);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(gyro_When() == GYRO_NOT_PADDLE && fastest == 0, "paddle, the other way round");
    SDL_SetJoystickVirtualButton(s_real, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, false);
    gyro_Next(1);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(gyro_When() == GYRO_HELD && fastest == 0, "held: not without the left stick");
    SDL_SetJoystickVirtualButton(SDL_GetJoystickFromID(steam), SDL_GAMEPAD_BUTTON_LEFT_STICK, true);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(fastest > 0, "held: with it");
    gyro_Next(1);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(gyro_When() == GYRO_NOT_HELD && fastest == 0, "the other way round");
    gyro_Next(1);
    gyro_Next(0);
    Turn(20, 0, 0, 0.2f, 100, ship, &fastest);
    Check(gyro_Strength() == GYRO_OFF && fastest == 0, "off");

    // A phone, turned left (its right edge up): tilted back it turns about its y axis, backwards
    float pad[3];
    gyro_FromScreen((float[]){0, -1, 0}, 0, 0, pad);
    Check(pad[0] == 1 && pad[1] == 0 && pad[2] == 0, "phone: tilted back");
    gyro_FromScreen((float[]){0, 1, 0}, 0, 1, pad);
    Check(pad[0] == 1, "phone, the other way up: tilted back");
    gyro_FromScreen((float[]){0, 0, -1}, 0, 0, pad);
    Check(pad[1] == -1, "phone: turned right like a wheel");
    gyro_FromScreen((float[]){1, 0, 0}, 1, 0, pad);
    Check(pad[0] == 1, "tablet: tilted back");
    // Pilots: one from before pads could rumble gets force feedback on, and one who turns it off keeps it off
    mkdir("pilot", 0777);
    memset(&g_Settings, 0, sizeof g_Settings);
    FILE* f = fopen("pilot/old.sav", "wb");
    const u32 version = 0x1000f;
    char entry[0x14 + 4 + 0x44] = "OLD";
    fwrite(&version, 4, 1, f), fwrite(entry, sizeof entry, 1, f), fwrite(&g_Settings, 0x388, 1, f);
    fclose(f);
    Check(Profile_Load(0, "pilot\\old.sav") == 0 && g_Settings.deviceOptions[0][5] == 1, "an older pilot gets rumble");
    g_Settings.deviceOptions[0][5] = 0;
    Check(Profile_Save(0, "pilot\\new.sav") == 0, "saved with it off");
    g_Settings.deviceOptions[0][5] = 1;
    Check(Profile_Load(0, "pilot\\new.sav") == 0 && g_Settings.deviceOptions[0][5] == 0, "it stays off");
    // the setting follows the joystick in use
    g_CurrentPlayer = 0;
    g_Settings.deviceOptions[0][5] = 1;
    g_SelectedJoystick = 1;
    g_InputDevices.joysticks[1].forceFeedback = 0;
    Settings_ApplyForceFeedback();
    Check(g_FFDisabled == 1, "no force feedback on a pad that cannot rumble");
    g_InputDevices.joysticks[1].forceFeedback = 1;
    Settings_ApplyForceFeedback();
    Check(g_FFDisabled == 0, "and on one that can, also when it is not the first");

    if (argc > 1)
        Page(argv[1]);
    fflush(stdout);
    _exit(s_bad);
}
