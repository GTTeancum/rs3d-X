// RE_SDL with RE_ENHANCEMENTS: steering with the motion sensor (gyro) of a pad, the Steam Deck or a phone.
//
// It turns the ship by a multiple of the degrees that the pad is turned by, on top of the stick and never faster than the
// stick can (Craft_Fly, craft/cockpit.c). It does not go through the stick's value: the stick has a dead zone and a squared
// response, which would swallow the small movements this is for.
//
// Steam shows a game its own pad, which has no gyro, and tells SDL to leave out the real ones, in environment variables that
// SDL reads as hints. With the gyro on, gyro_Start takes that back, so that SDL opens the real pad as well: the game still
// plays with Steam's (sdl/input.c leaves the real one out), and only the gyro comes from here.
#include "sdl/gyro.h"
#ifdef RE_GYRO
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "re/hook.h"
#include "main/game.h"
#include "main/game_flags.h"
#include "pc/option_pages.h"
#include "re/globals.h"
#ifdef __ANDROID__
#include "linux/touch.h"
#endif

// ---- settings ----

static int s_strength = -1, s_when, s_invert;      // -1: not read yet
static int s_usedAtStart;

static void Read(void)
{
    if (s_strength >= 0)
        return;
    DWORD v;
    s_when = option_Load("GyroWhen", REG_DWORD, &v, sizeof v) && v < GYRO_WHENS ? (int)v : GYRO_ALWAYS;
    s_invert = option_Load("GyroInvert", REG_DWORD, &v, sizeof v) && v != 0;
    s_strength = option_Load("Gyro", REG_DWORD, &v, sizeof v) && v < GYRO_STRENGTHS ? (int)v : GYRO_OFF;
}

int gyro_Strength(void) { Read(); return s_strength; }
int gyro_When(void) { Read(); return s_when; }

void gyro_Next(int when)
{
    Read();
    // the paddles first: the game has nothing on them, but a pilot may have on the stick
    static const u8 next[GYRO_WHENS] = {GYRO_PADDLE, GYRO_NOT_HELD, GYRO_ALWAYS, GYRO_NOT_PADDLE, GYRO_HELD};
    int* setting = when ? &s_when : &s_strength;
    *setting = when ? next[s_when] : (s_strength + 1) % GYRO_STRENGTHS;
    const DWORD v = (DWORD)*setting;
    option_Save(when ? "GyroWhen" : "Gyro", REG_DWORD, &v, sizeof v);
}

// ---- Steam ----

static char *s_ignored, *s_except;                 // Steam's lists of pads: "0x054c/0x0ce6,..."

static int Listed(const char* list, unsigned vendor, unsigned product)
{
    while (list && (list = strstr(list, "0x")) != NULL) {
        char* end;
        const unsigned v = (unsigned)strtoul(list, &end, 16);
        const char* second = strstr(end, "0x");
        if (!second)
            break;
        const unsigned p = (unsigned)strtoul(second, &end, 16);
        if (v == vendor && p == product)
            return 1;
        list = end;
    }
    return 0;
}

static char* Take(const char* hint)
{
    const char* v = SDL_GetHint(hint);
    return v && *v ? SDL_strdup(v) : NULL;
}

void gyro_Start(void)
{
    if (s_ignored || s_except)
        return;
    s_ignored = Take(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES);
    s_except = Take(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT);
    s_usedAtStart = gyro_Strength() != GYRO_OFF;
    if (!s_usedAtStart || (!s_ignored && !s_except))
        return;
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES, "", SDL_HINT_OVERRIDE);      // over the environment
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "", SDL_HINT_OVERRIDE);
    re_Log("gyro: Steam's list of hidden pads is taken back, for their gyro\n");
}

// `id`: an SDL_JoystickID. Its own numbers are in the GUID: for Steam's pad SDL_GetJoystickVendorForID gives those of the real
// one behind it, which is on the list.
int gyro_HiddenBySteam(unsigned id)
{
    Uint16 vendor = 0, product = 0;
    SDL_GetJoystickGUIDInfo(SDL_GetJoystickGUIDForID(id), &vendor, &product, NULL, NULL);
    if (vendor == 0x28de && product == 0x11ff)     // Steam's own
        return 0;
    return s_except ? !Listed(s_except, vendor, product) : Listed(s_ignored, vendor, product);
}

int gyro_NeedsRestart(void) { return gyro_Strength() != GYRO_OFF && !s_usedAtStart && (s_ignored || s_except); }

// ---- the sensor ----

static SDL_Gamepad* s_pad;                         // with a gyro; opened here
static float s_rate[3];                            // radians a second, about the axes of a pad that lies flat: right, up, to the player
static Uint64 s_read, s_looked;                    // when, in ms

static void ClosePad(void)
{
    if (!s_pad)
        return;
    SDL_SetGamepadSensorEnabled(s_pad, SDL_SENSOR_GYRO, false);
    SDL_CloseGamepad(s_pad);
    s_pad = NULL;
}

static SDL_Gamepad* OpenWithGyro(SDL_JoystickID id)
{
    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (pad && SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO) && SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true)) {
        re_Log("gyro: %s\n", SDL_GetGamepadName(pad));
        return pad;
    }
    if (pad)
        SDL_CloseGamepad(pad);
    return NULL;
}

// The pad the game plays with, or, if that is Steam's, one that Steam hides.
static void FindPad(SDL_Gamepad* played)
{
    const SDL_JoystickID id = SDL_GetGamepadID(played);
    if (s_pad && SDL_GamepadConnected(s_pad) &&
        (SDL_GetGamepadID(s_pad) == id || gyro_HiddenBySteam(SDL_GetGamepadID(s_pad))))
        return;
    if (s_looked && SDL_GetTicks() - s_looked < 2000)
        return;
    s_looked = SDL_GetTicks();
    ClosePad();
    s_pad = OpenWithGyro(id);
    if (s_pad || (!s_ignored && !s_except))
        return;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n && !s_pad; i++)
        if (gyro_HiddenBySteam(ids[i]))
            s_pad = OpenWithGyro(ids[i]);
    SDL_free(ids);
}

// A device's own sensor counts from its screen as it is held when not turned; the axes of a pad depend on how it is turned now.
void gyro_FromScreen(const float in[3], int naturalLandscape, int flipped, float out[3])
{
    const float side = flipped ? -1.0f : 1.0f;
    const float right = naturalLandscape ? side * in[0] : -side * in[1], up = naturalLandscape ? side * in[1] : side * in[0];
    out[0] = right;
    out[1] = in[2];
    out[2] = -up;
}

#ifdef __ANDROID__
static SDL_Sensor* s_sensor;

static void ReadPhone(void)
{
    static int tried;
    if (!s_sensor && !tried) {
        tried = 1;
        int n = 0;
        SDL_SensorID* ids = SDL_InitSubSystem(SDL_INIT_SENSOR) ? SDL_GetSensors(&n) : NULL;
        for (int i = 0; i < n && !s_sensor; i++)
            if (SDL_GetSensorTypeForID(ids[i]) == SDL_SENSOR_GYRO)
                s_sensor = SDL_OpenSensor(ids[i]);
        SDL_free(ids);
        re_Log("gyro: the device's own: %s\n", s_sensor ? SDL_GetSensorName(s_sensor) : "none");
    }
    float raw[3];
    if (!s_sensor || !SDL_GetSensorData(s_sensor, raw, 3))
        return;
    const SDL_DisplayID screen = SDL_GetPrimaryDisplay();
    gyro_FromScreen(raw, SDL_GetNaturalDisplayOrientation(screen) == SDL_ORIENTATION_LANDSCAPE,
                    SDL_GetCurrentDisplayOrientation(screen) == SDL_ORIENTATION_LANDSCAPE_FLIPPED, s_rate);
    s_read = SDL_GetTicks();
}
#endif

// Is a button on the back of the pad held? Steam's own pad has none, so the real one is asked as well.
static int PaddleHeld(SDL_Gamepad* pad)
{
    return pad && (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1) || SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1) ||
                   SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2) || SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2));
}

void gyro_Poll(void* device)
{
    SDL_Gamepad* played = sdl_DevicePad(device);
    if (gyro_Strength() == GYRO_OFF || !played) {
        ClosePad();
#ifdef __ANDROID__
        if (s_sensor) {            // it costs power
            SDL_CloseSensor(s_sensor);
            s_sensor = NULL;
        }
#endif
        s_read = 0;
        return;
    }
#ifdef __ANDROID__
    if (touch_IsVirtual(SDL_GetGamepadID(played))) {   // the controls on the screen: no stick to click
        ReadPhone();
        return;
    }
#endif
    FindPad(played);
    const int held = s_when == GYRO_PADDLE || s_when == GYRO_NOT_PADDLE ? PaddleHeld(played) || PaddleHeld(s_pad)
                                                                        : SDL_GetGamepadButton(played, SDL_GAMEPAD_BUTTON_LEFT_STICK);
    if (s_pad && (s_when == GYRO_ALWAYS || held == (s_when == GYRO_HELD || s_when == GYRO_PADDLE)) &&
        SDL_GetGamepadSensorData(s_pad, SDL_SENSOR_GYRO, s_rate, 3))
        s_read = SDL_GetTicks();
    else
        s_read = 0;
}

// ---- steering ----

#define DEGREES 57.29578f
#define SMOOTH  0.05f                              // seconds
#define STILL   0.6f                               // degrees a second: a pad on a table reads a little

static float s_left[2];                            // degrees that the ship still has to turn

// One axis: takes in what the pad turned and gives the ship's rate. A quick flick is not lost but caught up with, for a moment.
static float Follow(float* left, float rate, float dt, float max)
{
    rate = fabsf(rate) <= STILL ? 0.0f : rate - copysignf(STILL, rate);
    *left += rate * dt;
    const float most = max * 0.25f;
    *left = *left > most ? most : *left < -most ? -most : *left;
    if (fabsf(*left) < 0.01f && rate == 0.0f)
        *left = 0.0f;
    float out = *left / (dt > SMOOTH ? dt : SMOOTH);
    out = out > max ? max : out < -max ? -max : out;
    *left -= out * dt;
    return out;
}

void gyro_Steer(float dt, float maxTurn, float maxPitch, float* turn, float* pitch)
{
    static const float factor[GYRO_STRENGTHS] = {0.0f, 1.0f, 2.0f, 3.0f};
    *turn = *pitch = 0.0f;
    if (gyro_Strength() == GYRO_OFF || dt <= 0.0f || g_LoopMode != LOOPMODE_PLAY || (g_GameInfo.flags & GAMEF_DEMO)) {
        s_left[0] = s_left[1] = 0.0f;
        return;
    }
    const int fresh = s_read != 0 && SDL_GetTicks() - s_read < 250;      // not without the focus
    const float k = fresh ? DEGREES * factor[s_strength] : 0.0f;
    // To the right: turned flat like a tray, or like a steering wheel. Both, so it does not matter how upright it is held.
    *turn = Follow(&s_left[0], -(s_rate[1] + s_rate[2]) * k, dt, maxTurn);
    *pitch = Follow(&s_left[1], (s_invert ? -s_rate[0] : s_rate[0]) * k, dt, maxPitch);
}
#endif
