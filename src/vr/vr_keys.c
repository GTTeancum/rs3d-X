// A keyboard for the menus' text fields (pilot names, the passcode) in a headset: the laser pointer types on it, or a gamepad's
// stick and A; B deletes. Not original code.
#include "vr/vr.h"
#ifdef RE_VR
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "pc/option_pages.h"
#include "vr/vr_keys.h"

enum { SHIFT = 1, DEL, CANCEL, OK };
typedef struct Key { char c; u8 x, y, w; const char* name; } Key;     // in tenths of the width; c < ' ': one of the above
static const Key s_keys[] = {
    {'1', 0, 0, 1}, {'2', 1, 0, 1}, {'3', 2, 0, 1}, {'4', 3, 0, 1}, {'5', 4, 0, 1}, {'6', 5, 0, 1}, {'7', 6, 0, 1}, {'8', 7, 0, 1}, {'9', 8, 0, 1}, {'0', 9, 0, 1},
    {'Q', 0, 1, 1}, {'W', 1, 1, 1}, {'E', 2, 1, 1}, {'R', 3, 1, 1}, {'T', 4, 1, 1}, {'Y', 5, 1, 1}, {'U', 6, 1, 1}, {'I', 7, 1, 1}, {'O', 8, 1, 1}, {'P', 9, 1, 1},
    {'A', 0, 2, 1}, {'S', 1, 2, 1}, {'D', 2, 2, 1}, {'F', 3, 2, 1}, {'G', 4, 2, 1}, {'H', 5, 2, 1}, {'J', 6, 2, 1}, {'K', 7, 2, 1}, {'L', 8, 2, 1}, {'\'', 9, 2, 1},
    {SHIFT, 0, 3, 1, "ABC"}, {'Z', 1, 3, 1}, {'X', 2, 3, 1}, {'C', 3, 3, 1}, {'V', 4, 3, 1}, {'B', 5, 3, 1}, {'N', 6, 3, 1}, {'M', 7, 3, 1}, {'-', 8, 3, 1}, {'.', 9, 3, 1},
    {DEL, 0, 4, 2, "DELETE"}, {' ', 2, 4, 4, "SPACE"}, {CANCEL, 6, 4, 2, "CANCEL"}, {OK, 8, 4, 2, "OK"},
};
enum { KEYS = SDL_arraysize(s_keys), NONE = -1, TOP = 116, STEP = 88, SIDE = 12, GAP = 5 };

static SDL_SpinLock s_lock;                       // all below: the game's thread asks, the renderer's points and paints
static char s_text[64];
static int s_whole;                               // the text that was there is selected: the first key replaces it
static int s_max, s_passcode, s_shift, s_at, s_pointed, s_wasDown, s_result, s_dirty;
static SDL_AtomicInt s_shown;

static int There(int k) { return !s_passcode || s_keys[k].c == ' ' || (s_keys[k].c >= 'A' && s_keys[k].c <= 'Z') || (s_keys[k].c < ' ' && s_keys[k].c != SHIFT); }

static void Press(int k)
{
    const char c = k == NONE ? 0 : s_keys[k].c;
    if (s_whole && (c == DEL || c >= ' ')) {
        *s_text = 0;
        s_shift = 1;
    }
    s_whole &= !c || c == SHIFT;
    const size_t n = strlen(s_text);
    if (c == SHIFT) {
        s_shift ^= 1;
    } else if (c == DEL) {
        if (n)
            s_text[n - 1] = 0;
        s_shift = n < 2 || s_text[n - 2] == ' ';
    } else if (c == CANCEL || c == OK) {
        s_result = c == OK && n ? 1 : 2;
    } else if (c >= ' ' && (int)n < s_max) {
        s_text[n] = c >= 'A' && c <= 'Z' && !s_shift && !s_passcode ? (char)(c + 0x20) : c;
        s_text[n + 1] = 0;
        s_shift = c == ' ';                       // each word starts with a capital
    }
    s_dirty = 1;
}

int vrkeys_Shown(void) { return SDL_GetAtomicInt(&s_shown); }
void vrkeys_Repaint(void) { s_dirty = 1; }

void vrkeys_Point(int on, f32 x, f32 y, int pressed)
{
    int k = NONE;
    const f32 px = x * KEYS_W - SIDE, py = y * KEYS_H - TOP;
    for (int i = 0; on && i < KEYS; i++) {
        const f32 w = (KEYS_W - 2 * SIDE) / 10.0f;
        if (px >= (f32)s_keys[i].x * w && px < (f32)(s_keys[i].x + s_keys[i].w) * w && py >= (f32)(s_keys[i].y * STEP) && py < (f32)((s_keys[i].y + 1) * STEP) && There(i))
            k = i;
    }
    SDL_LockSpinlock(&s_lock);
    if (k != s_pointed) {                         // a stick may have gone elsewhere since
        s_pointed = s_at = k;
        s_dirty = 1;
    }
    if (pressed && !s_wasDown && k != NONE && !s_result) {
        s_at = k;
        Press(k);
    }
    s_wasDown = pressed;
    SDL_UnlockSpinlock(&s_lock);
}

// ---- a gamepad ----

enum { PAD_PRESS = 1, PAD_BACK = 2, PAD_DONE = 4, PAD_GO = 8 };
static int Pads(int* dx, int* dy)
{
    int held = 0, n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    *dx = *dy = 0;
    for (int i = 0; i < n; i++) {
        SDL_Gamepad* p = SDL_GetGamepadFromID(ids[i]);          // the game has opened it
        if (!p)
            continue;
        const int x = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTY);
        *dx += (x > 18000 || SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) - (x < -18000 || SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        *dy += (y > 18000 || SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) - (y < -18000 || SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_UP));
        held |= (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_SOUTH) ? PAD_PRESS : 0) | (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_EAST) ? PAD_BACK : 0) |
                (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_START) ? PAD_DONE : 0);
    }
    SDL_free(ids);
    return held | (*dx || *dy ? PAD_GO : 0);
}

static int Next(int from, int dx, int dy)
{
    if (from == NONE)
        return 14;                                // in the middle: T
    const f32 x = (f32)s_keys[from].x + (f32)s_keys[from].w / 2, y = s_keys[from].y;
    int best = from;
    f32 least = 1e9f;
    for (int i = 0; i < KEYS; i++) {
        const f32 ox = (f32)s_keys[i].x + (f32)s_keys[i].w / 2 - x, oy = s_keys[i].y - y;
        const f32 along = dx ? ox * (f32)dx : oy * (f32)dy, off = dx ? fabsf(oy) * 100 : fmaxf(fabsf(ox) - (f32)s_keys[i].w / 2, 0) + 0.01f * fabsf(ox);
        if (along > 0.1f && There(i) && along * (dx ? 1 : 10) + off < least) {
            least = along * (dx ? 1 : 10) + off;
            best = i;
        }
    }
    return best;
}

int vr_AskText(char* text, int max, int passcode)
{
    if (!vr_Running())
        return 0;
    SDL_LockSpinlock(&s_lock);
    size_t n = 0;
    for (; !passcode && n < sizeof s_text - 1 && (int)n < max && text[n]; n++)      // the empty passcode box holds dashes
        s_text[n] = text[n] >= ' ' && text[n] <= '~' ? text[n] : ' ';
    s_text[n] = 0;
    s_max = SDL_min(max, (int)sizeof s_text - 1);
    s_passcode = passcode;
    s_shift = 1;
    s_whole = n > 0;
    s_at = s_pointed = NONE;
    s_wasDown = s_dirty = 1;                      // the pull that opened the field is not one for a key
    s_result = 0;
    SDL_UnlockSpinlock(&s_lock);
    SDL_SetAtomicInt(&s_shown, 1);

    int result = 0, before = ~0;
    DWORD again = 0;
    f32 x, y;
    while (!result) {
        Sleep(5);
        if (!vr_Session())
            break;
#ifndef _WIN32
        extern int window_Quitting(void);         // window.c
        if (window_Quitting())
            break;
#endif
        vr_Pointer(&x, &y);                       // the pointer stays there while the menu waits
        int dx, dy;
        const int held = Pads(&dx, &dy), pressed = held & ~before;
        const DWORD now = GetTickCount();
        SDL_LockSpinlock(&s_lock);
        if (pressed & PAD_GO || (held & PAD_GO && (s32)(now - again) >= 0)) {
            again = now + (pressed & PAD_GO ? 400 : 130);
            s_at = Next(s_at, dx > 0 ? 1 : dx < 0 ? -1 : 0, dx ? 0 : dy > 0 ? 1 : -1);
            s_dirty = 1;
        }
        if (pressed & PAD_PRESS)
            Press(s_at);
        if (pressed & PAD_BACK) {
            if (*s_text)
                Press(KEYS - 4);
            else
                s_result = 2;
        }
        if (pressed & PAD_DONE)
            Press(KEYS - 1);
        result = s_result;
        SDL_UnlockSpinlock(&s_lock);
        before = held;
    }
    SDL_SetAtomicInt(&s_shown, 0);
    // what closed it must not press a button of the menu too
    const DWORD closed = GetTickCount();
    do {
        int dx, dy;
        Sleep(20);
        if (!(vr_Pointer(&x, &y) & 2) && !(Pads(&dx, &dy) & ~PAD_GO))
            break;
    } while (GetTickCount() - closed < 1500);
    if (result == 1)
        strcpy(text, s_text);
    return result ? result : 2;
}

#ifndef __ANDROID__
static int s_fieldResult;
void keyboard_AskField(char* text, int max, int passcode) { s_fieldResult = vr_AskText(text, max, passcode); }
int keyboard_FieldResult(void) { return s_fieldResult; }
#endif

// ---- the picture ----

// Letters as lines between points of a grid, x 0..4 and y 0..6; small ones are smaller capitals, as on the keys.
static const char* Strokes(char c)
{
    static const char* const letters[26] = {
        "0602204246 0444", "00063645443303 3342413000", "4130100105163645", "00062644422000", "40000646 0333", "400006 0333", "41301001051636454323",
        "0006 4046 0343", "1030 2026 1636", "4045361605", "0006 400346", "000646", "0600234046", "06004640", "100105163645413010", "06003041423303",
        "100105163645413010 2446", "06003041423303 2346", "413010010213334445361605", "0040 2026", "000516364540", "002640", "0016233640", "0046 4006",
        "002340 2326", "00400646"};
    static const char* const digits[10] = {"100105163645413010 0541", "112026 1636", "01103041420646", "011030414233 13334445361605", "300444 3036",
        "400002324345361605", "4130100105163645443303", "004026", "13020110304142331304051636454433", "0516364541301001021343"};
    if (c >= 'a' && c <= 'z')
        c -= 0x20;
    return c >= 'A' && c <= 'Z' ? letters[c - 'A'] : c >= '0' && c <= '9' ? digits[c - '0'] : c == ' ' ? "" : c == '\'' ? "2022" :
           c == '-' ? "1333" : c == '.' ? "2626" : c == '_' ? "0646" : "01103041422324 2626";
}

// Painted here and then copied: Dot reads what is there already, which takes very long in the memory that the graphics card
// reads from (a whole keyboard: many frames of the headset). It is kept, so that only what changed is painted again.
static u8 s_out[KEYS_W * KEYS_H * 4];
static void Dot(int x, int y, const u8 colour[3], f32 a)
{
    if (x < 0 || y < 0 || x >= KEYS_W || y >= KEYS_H || a <= 0.0f)
        return;
    u8* p = s_out + (y * KEYS_W + x) * 4;
    for (int i = 0; i < 3; i++)
        p[i] = (u8)((f32)p[i] + ((f32)colour[i] - (f32)p[i]) * fminf(a, 1.0f));
}

static void Box(int x, int y, int w, int h, const u8 fill[3], const u8 edge[3])
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            Dot(x + i, y + j, i < 2 || j < 2 || i >= w - 2 || j >= h - 2 ? edge : fill, 1.0f);
}

static f32 Small(char c) { return c >= 'a' && c <= 'z' ? 0.76f : 1.0f; }
static f32 Width(const char* s, f32 size)         // size: of a capital's height
{
    f32 w = 0;
    for (; *s; s++)
        w += size * Small(*s) * (*s == ' ' ? 0.6f : 0.95f);
    return w;
}

static void Text(const char* s, f32 x, f32 y, f32 size, const u8 colour[3])          // y: the middle
{
    const f32 thick = size * 0.075f;
    for (; *s; x += Width((char[]){*s, 0}, size), s++) {
        const f32 unit = size * Small(*s) / 6, left = x + unit * 0.7f, top = y + size / 2 - unit * 6;
        const char* p = Strokes(*s);
        for (int j = (int)(top - thick - 1); j <= (int)(top + 6 * unit + thick + 1); j++)
            for (int i = (int)(left - thick - 1); i <= (int)(left + 4 * unit + thick + 1); i++) {
                f32 nearest = 1e9f;
                for (const char* q = p; *q; q += 2) {
                    if (*q == ' ')
                        q++;
                    if (!q[2] || q[2] == ' ')
                        continue;
                    const f32 ax = left + (f32)(q[0] - '0') * unit, ay = top + (f32)(q[1] - '0') * unit;
                    const f32 bx = (f32)(q[2] - q[0]) * unit, by = (f32)(q[3] - q[1]) * unit, len = bx * bx + by * by;
                    const f32 ox = (f32)i + 0.5f - ax, oy = (f32)j + 0.5f - ay;
                    const f32 t = len > 0 ? fminf(fmaxf((ox * bx + oy * by) / len, 0), 1) : 0;
                    nearest = fminf(nearest, hypotf(ox - t * bx, oy - t * by));
                }
                Dot(i, j, colour, thick + 0.5f - nearest);
            }
    }
}

int vrkeys_Paint(u8* rgba)
{
    static const u8 panel[3] = {14, 18, 20}, plate[3] = {30, 40, 42}, lit[3] = {150, 70, 0}, line[3] = {0, 130, 115}, gold[3] = {255, 175, 0}, white[3] = {235, 240, 240};
    char text[sizeof s_text];
    SDL_LockSpinlock(&s_lock);
    const int dirty = s_dirty, at = s_at, shift = s_shift || s_passcode, passcode = s_passcode, whole = s_whole;
    s_dirty = 0;
    strcpy(text, s_text);
    SDL_UnlockSpinlock(&s_lock);
    if (!dirty)
        return 0;
    static struct { int kind, whole; char text[sizeof s_text]; u8 looks[KEYS]; } was;      // kind: 0 nothing yet, 1 name, 2 passcode
    const int all = was.kind != 1 + passcode, retype = all || was.whole != whole || strcmp(was.text, text) != 0;
    was.kind = 1 + passcode;
    was.whole = whole;
    strcpy(was.text, text);
    if (all) {
        memset(s_out, 255, sizeof s_out);
        Box(0, 0, KEYS_W, KEYS_H, panel, line);
        Text(passcode ? "PASSCODE" : "PILOT NAME", SIDE + 12, 58, 26, line);
    }
    const int field = SIDE + 24 + (int)Width("PILOT NAME", 26);
    if (retype) {
        Box(field, 18, KEYS_W - SIDE - GAP - field, 80, plate, line);
        f32 size = 42;
        while (Width(text, size) > (f32)(KEYS_W - SIDE - field - 60))
            size -= 2;
        if (whole)
            Box(field + 10, 30, 12 + (int)Width(text, size), 56, lit, lit);
        Text(text, (f32)field + 14, 58, size, whole ? white : gold);
        if (!whole)
            Box(field + 20 + (int)Width(text, size), 36, 4, 44, white, white);
    }
    for (int i = 0; i < KEYS; i++) {
        const Key* k = &s_keys[i];
        const u8 look = (u8)(1 | (i == at) << 1 | (shift != 0) << 2);
        if (!There(i) || (!all && was.looks[i] == look))
            continue;
        was.looks[i] = look;
        const f32 w = (KEYS_W - 2 * SIDE) / 10.0f;
        const int x = SIDE + (int)(k->x * w) + GAP, y = TOP + k->y * STEP + GAP, kw = (int)(k->w * w) - 2 * GAP;
        const char one[2] = {k->c >= 'A' && k->c <= 'Z' && !shift ? (char)(k->c + 0x20) : k->c, 0};
        const char* name = k->name ? k->name : one;
        const f32 h = k->name ? 24 : 38;
        Box(x, y, kw, STEP - 2 * GAP, i == at ? lit : plate, i == at || (k->c == SHIFT && shift) ? gold : line);
        Text(name, (f32)x + ((f32)kw - Width(name, h)) / 2, (f32)y + STEP / 2.0f - GAP, h, i == at ? white : gold);
    }
    memcpy(rgba, s_out, sizeof s_out);
    return 1;
}
#endif
