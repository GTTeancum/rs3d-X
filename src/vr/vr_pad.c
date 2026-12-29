// The headset's controllers. To the game they are one gamepad like any other (SDL's virtual joystick, sdl/input.c), so the pilot's
// bindings, the menus and the rumble work as with a real one.
#include "vr/vr.h"
#ifdef RE_VR
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>
#define XR_NO_PROTOTYPES
#include "openxr/openxr.h"

#include "vr/vr_pad.h"

#define FRAME "/interaction_profiles/valve/frame_controller_valve"
#define TOUCH "/interaction_profiles/oculus/touch_controller"
#define INDEX "/interaction_profiles/valve/index_controller"

// Touch and Index have two buttons on each hand, not four on the right one. So that the right hand fires both weapons, HAND's
// buttons trade A and X in flight: right A fires, left A (Touch: X) is the boost. In the menus right A selects, as on any pad.
// GRIP is a button too, but only when squeezed on purpose: from GRIP_ON until less than GRIP_OFF. Index's "value" is how far the
// hand is closed, which is all the way for a hand that only holds the controller; its "force" is how hard it squeezes.
enum { PRESS, PULL, STICK, HAND, GRIP };
#define GRIP_ON  0.5f
#define GRIP_OFF 0.25f
typedef struct Control {
    u8 kind;
    s8 to;                 // SDL_GAMEPAD_BUTTON_*, or the (first) SDL_GAMEPAD_AXIS_*
    const char* name;
    const char* paths[3];  // below /user/hand/: the Frame's controllers, Oculus Touch, Index
} Control;
static const Control s_controls[] = {
    {STICK, SDL_GAMEPAD_AXIS_LEFTX, "left_stick", {"left/input/thumbstick", "left/input/thumbstick", "left/input/thumbstick"}},
    {STICK, SDL_GAMEPAD_AXIS_RIGHTX, "right_stick", {"right/input/thumbstick", "right/input/thumbstick", "right/input/thumbstick"}},
    {PULL, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, "left_trigger", {"left/input/trigger/value", "left/input/trigger/value", "left/input/trigger/value"}},
    {PULL, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, "right_trigger", {"right/input/trigger/value", "right/input/trigger/value", "right/input/trigger/value"}},
    {PRESS, SDL_GAMEPAD_BUTTON_SOUTH, "a", {"right/input/a/click"}},
    {HAND, SDL_GAMEPAD_BUTTON_SOUTH, "right_a", {NULL, "right/input/a/click", "right/input/a/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_EAST, "b", {"right/input/b/click", "right/input/b/click", "right/input/b/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_WEST, "x", {"right/input/x/click"}},
    {HAND, SDL_GAMEPAD_BUTTON_WEST, "left_a", {NULL, "left/input/x/click", "left/input/a/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_NORTH, "y", {"right/input/y/click", "left/input/y/click", "left/input/b/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_START, "menu", {"right/input/menu/click", "left/input/menu/click", "left/input/trackpad/force"}},
    {PRESS, SDL_GAMEPAD_BUTTON_BACK, "view", {"left/input/view/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_LEFT_STICK, "left_stick_click", {"left/input/thumbstick/click", "left/input/thumbstick/click", "left/input/thumbstick/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_RIGHT_STICK, "right_stick_click", {"right/input/thumbstick/click", "right/input/thumbstick/click", "right/input/thumbstick/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "left_bumper", {"left/input/bumper/click"}},
    {GRIP, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "left_grip", {NULL, "left/input/squeeze/value", "left/input/squeeze/force"}},
    {PRESS, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "right_bumper", {"right/input/bumper/click"}},
    {GRIP, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "right_grip", {NULL, "right/input/squeeze/value", "right/input/squeeze/force"}},
    {PRESS, SDL_GAMEPAD_BUTTON_DPAD_UP, "up", {"left/input/dpad_up/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "down", {"left/input/dpad_down/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_DPAD_LEFT, "left", {"left/input/dpad_left/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "right", {"left/input/dpad_right/click"}},
    {PRESS, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "right_pad", {NULL, NULL, "right/input/trackpad/force"}},   // the cockpit, and back
};
enum { CONTROLS = SDL_arraysize(s_controls) };

#define XR_FUNCTIONS(X) \
    X(StringToPath) X(CreateActionSet) X(DestroyActionSet) X(CreateAction) X(SuggestInteractionProfileBindings) \
    X(AttachSessionActionSets) X(SyncActions) X(GetActionStateBoolean) X(GetActionStateFloat) X(GetActionStateVector2f) \
    X(ApplyHapticFeedback) X(CreateActionSpace) X(LocateSpace)
#define X(name) static PFN_xr##name xr_##name;
XR_FUNCTIONS(X)
#undef X

static XrInstance s_instance;
static XrSession s_session;
static XrActionSet s_set;
static XrAction s_actions[CONTROLS], s_rumble, s_aim[2];
static XrSpace s_aimSpace[2];
static s8 s_held[CONTROLS];                      // of HAND and GRIP: the button it is until it is let go, + 1; 0: not pressed
static f32 s_pull[2];
static int s_keep, s_kept[2];                    // the triggers; s_kept: not let go since
static SDL_JoystickID s_id;
static SDL_Joystick* s_pad;
static SDL_AtomicInt s_shake;                     // low << 16 | high, from the game's thread
static int s_shaken;

const char* vrpad_Extension(void) { return "XR_VALVE_frame_controller_interaction"; }

static XrPath Path(const char* text)
{
    XrPath p = XR_NULL_PATH;
    xr_StringToPath(s_instance, text, &p);
    return p;
}

static int Suggest(XrPath profile, const XrActionSuggestedBinding* b, u32 n)
{
    const XrInteractionProfileSuggestedBinding all = {XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING, NULL, profile, n, b};
    return n && XR_SUCCEEDED(xr_SuggestInteractionProfileBindings(s_instance, &all));
}

// One path that the runtime does not know spoils the whole list, so each is tried alone first.
static void Bind(int kind, const char* name)
{
    static const char* const more[] = {"left/output/haptic", "right/output/haptic", "left/input/aim/pose", "right/input/aim/pose"};
    const XrAction moreActions[] = {s_rumble, s_rumble, s_aim[0], s_aim[1]};
    XrActionSuggestedBinding b[CONTROLS + 4];
    const XrPath profile = Path(name);
    u32 n = 0;
    for (int i = 0; i < CONTROLS + 4; i++) {
        const char* below = i < CONTROLS ? s_controls[i].paths[kind] : more[i - CONTROLS];
        if (!below)
            continue;
        char path[96];
        snprintf(path, sizeof path, "/user/hand/%s", below);
        b[n] = (XrActionSuggestedBinding){i < CONTROLS ? s_actions[i] : moreActions[i - CONTROLS], Path(path)};
        if (Suggest(profile, &b[n], 1))
            n++;
        else
            re_Log("vr: %s has no %s", name, path);
    }
    if (Suggest(profile, b, n))
        re_Log("vr: %u controls of %s", n, name);
}

static XrAction MakeAction(XrActionType type, const char* name)
{
    XrActionCreateInfo info = {XR_TYPE_ACTION_CREATE_INFO};
    info.actionType = type;
    snprintf(info.actionName, sizeof info.actionName, "%s", name);
    snprintf(info.localizedActionName, sizeof info.localizedActionName, "%s", name);
    XrAction a = XR_NULL_HANDLE;
    xr_CreateAction(s_set, &info, &a);
    return a;
}

void vrpad_Begin(PFN_xrGetInstanceProcAddr get, XrInstance instance, XrSession session, int frame)
{
    s_instance = instance;
    s_session = session;
#define X(name) \
    if (!XR_SUCCEEDED(get(instance, "xr" #name, (PFN_xrVoidFunction*)&xr_##name)) || !xr_##name) { \
        re_Log("vr: no controllers, the runtime has no xr" #name); \
        return; \
    }
    XR_FUNCTIONS(X)
#undef X
    XrActionSetCreateInfo info = {XR_TYPE_ACTION_SET_CREATE_INFO};
    strcpy(info.actionSetName, "gamepad");
    strcpy(info.localizedActionSetName, "Gamepad");
    if (!XR_SUCCEEDED(xr_CreateActionSet(instance, &info, &s_set))) {
        s_set = XR_NULL_HANDLE;
        return;
    }
    static const XrActionType types[] = {XR_ACTION_TYPE_BOOLEAN_INPUT, XR_ACTION_TYPE_FLOAT_INPUT, XR_ACTION_TYPE_VECTOR2F_INPUT,
                                         XR_ACTION_TYPE_BOOLEAN_INPUT, XR_ACTION_TYPE_FLOAT_INPUT};
    for (int i = 0; i < CONTROLS; i++)
        s_actions[i] = MakeAction(types[s_controls[i].kind], s_controls[i].name);
    s_rumble = MakeAction(XR_ACTION_TYPE_VIBRATION_OUTPUT, "rumble");
    s_aim[0] = MakeAction(XR_ACTION_TYPE_POSE_INPUT, "left_aim");
    s_aim[1] = MakeAction(XR_ACTION_TYPE_POSE_INPUT, "right_aim");
    if (frame)
        Bind(0, FRAME);
    Bind(1, TOUCH);
    Bind(2, INDEX);
    const XrSessionActionSetsAttachInfo attach = {XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO, NULL, 1, &s_set};
    if (!XR_SUCCEEDED(xr_AttachSessionActionSets(session, &attach))) {
        re_Log("vr: the controllers could not be attached");
        xr_DestroyActionSet(s_set);
        s_set = XR_NULL_HANDLE;
        return;
    }
    for (int h = 0; h < 2; h++) {
        const XrActionSpaceCreateInfo space = {XR_TYPE_ACTION_SPACE_CREATE_INFO, NULL, s_aim[h], XR_NULL_PATH, {{0, 0, 0, 1}, {0, 0, 0}}};
        if (!XR_SUCCEEDED(xr_CreateActionSpace(session, &space, &s_aimSpace[h])))
            s_aimSpace[h] = XR_NULL_HANDLE;
    }
}

int vrpad_Aim(int hand, XrSpace space, XrTime time, XrPosef* pose)
{
    XrSpaceLocation at = {XR_TYPE_SPACE_LOCATION};
    const XrSpaceLocationFlags both = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
    if (!s_set || !s_aimSpace[hand] || !XR_SUCCEEDED(xr_LocateSpace(s_aimSpace[hand], space, time, &at)) || (at.locationFlags & both) != both)
        return 0;
    *pose = at.pose;
    return 1;
}
f32 vrpad_Pull(int hand) { return s_pull[hand]; }
void vrpad_KeepTriggers(int on) { s_keep = on; }

static bool SDLCALL Rumble(void* user, Uint16 low, Uint16 high)
{
    (void)user;
    SDL_SetAtomicInt(&s_shake, (int)((Uint32)low << 16 | high));
    return true;
}

// The pad is there from the first time that a controller is, so that it does not take the place of a real pad.
static void Attach(void)
{
    if (s_id || !SDL_WasInit(SDL_INIT_GAMEPAD))
        return;
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    d.name = "VR controllers";
    d.Rumble = Rumble;
    s_id = SDL_AttachVirtualJoystick(&d);
    s_pad = s_id ? SDL_OpenJoystick(s_id) : NULL;
    re_Log(s_pad ? "vr: the controllers are there" : "vr: no pad: %s", SDL_GetError());
}

static void Axis(int axis, f32 v)                 // -1..1
{
    v = v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
    SDL_SetJoystickVirtualAxis(s_pad, axis, (Sint16)(v * 32767.0f));
}

void vrpad_Update(int flying)
{
    if (!s_set)
        return;
    const XrActiveActionSet active = {s_set, XR_NULL_PATH};
    const XrActionsSyncInfo sync = {XR_TYPE_ACTIONS_SYNC_INFO, NULL, 1, &active};
    if (!XR_SUCCEEDED(xr_SyncActions(s_session, &sync)))
        return;
    u8 down[SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1] = {0};        // more than one control can be the same button
    // without the focus (the headset's own menu is open) nothing is active: all controls are let go
    for (int i = 0; i < CONTROLS; i++) {
        const Control* c = &s_controls[i];
        const XrActionStateGetInfo get = {XR_TYPE_ACTION_STATE_GET_INFO, NULL, s_actions[i], XR_NULL_PATH};
        XrActionStateBoolean press = {XR_TYPE_ACTION_STATE_BOOLEAN};
        XrActionStateFloat pull = {XR_TYPE_ACTION_STATE_FLOAT};
        XrActionStateVector2f stick = {XR_TYPE_ACTION_STATE_VECTOR2F};
        if (c->kind == PRESS || c->kind == HAND)
            xr_GetActionStateBoolean(s_session, &get, &press);
        else if (c->kind == PULL || c->kind == GRIP)
            xr_GetActionStateFloat(s_session, &get, &pull);
        else
            xr_GetActionStateVector2f(s_session, &get, &stick);
        if (press.isActive || pull.isActive || stick.isActive)
            Attach();
        if (c->kind == PULL) {
            const int h = c->to == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
            s_pull[h] = pull.isActive ? pull.currentState : 0.0f;
            s_kept[h] = s_keep || (s_kept[h] && s_pull[h] > 0.1f);
            if (s_kept[h])
                pull.currentState = 0.0f;
        }
        const int pressed = press.isActive && press.currentState;
        if (c->kind == HAND) {
            if (!pressed)
                s_held[i] = 0;
            else if (!s_held[i])
                s_held[i] = (s8)(1 + (!flying ? c->to : c->to == SDL_GAMEPAD_BUTTON_SOUTH ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_SOUTH));
        }
        if (c->kind == GRIP)
            s_held[i] = pull.isActive && pull.currentState > (s_held[i] ? GRIP_OFF : GRIP_ON) ? (s8)(1 + c->to) : 0;
        if (!s_pad)
            continue;
        if (c->kind == PRESS) {
            down[c->to] |= (u8)pressed;
        } else if (c->kind == HAND || c->kind == GRIP) {
            if (s_held[i])
                down[s_held[i] - 1] = 1;
        } else if (c->kind == PULL) {
            Axis(c->to, pull.isActive ? pull.currentState * 2.0f - 1.0f : -1.0f);
        } else {
            Axis(c->to, stick.isActive ? stick.currentState.x : 0.0f);
            Axis(c->to + 1, stick.isActive ? -stick.currentState.y : 0.0f);       // SDL's y is down
        }
    }
    for (int b = 0; s_pad && b < (int)sizeof down; b++)
        SDL_SetJoystickVirtualButton(s_pad, b, down[b]);
    const Uint32 shake = (Uint32)SDL_GetAtomicInt(&s_shake);
    if (shake || s_shaken) {                      // a little longer than a frame, again each frame; 0: ends by itself
        const f32 low = (f32)(shake >> 16) / 65535.0f, high = (f32)(shake & 0xffff) / 65535.0f;
        const XrHapticVibration v = {XR_TYPE_HAPTIC_VIBRATION, NULL, 50000000, XR_FREQUENCY_UNSPECIFIED, low > high ? low : high};
        const XrHapticActionInfo to = {XR_TYPE_HAPTIC_ACTION_INFO, NULL, s_rumble, XR_NULL_PATH};
        if (shake)
            xr_ApplyHapticFeedback(s_session, &to, (const XrHapticBaseHeader*)&v);
        s_shaken = shake != 0;
    }
}

void vrpad_End(void)
{
    if (s_set && xr_DestroyActionSet)
        xr_DestroyActionSet(s_set);
    s_set = XR_NULL_HANDLE;
    s_aimSpace[0] = s_aimSpace[1] = XR_NULL_HANDLE;   // gone with the session
    if (s_pad)
        SDL_CloseJoystick(s_pad);
    if (s_id)
        SDL_DetachVirtualJoystick(s_id);
    s_pad = NULL;
    s_id = 0;
}
#endif
