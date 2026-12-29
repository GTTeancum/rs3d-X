// The keyboard of the menus' text fields in a headset (vr_keys.c), a picture in front of the screen (vr.c).
#pragma once
#include "re/hook.h"
enum { KEYS_W = 1024, KEYS_H = 560 };
int  vr_AskText(char* text, int max, int passcode);   // the game's thread. 0: no headset, 1: typed, 2: cancelled
// ---- modern_dev.c's thread ----
int  vrkeys_Shown(void);
void vrkeys_Point(int on, f32 x, f32 y, int pressed);  // the laser pointer on the picture, 0..1
int  vrkeys_Paint(u8* rgba);                      // KEYS_W x KEYS_H; 0: as it was
void vrkeys_Repaint(void);                        // it is a new picture
