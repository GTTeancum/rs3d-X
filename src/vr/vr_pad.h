// The headset's controllers as a gamepad (vr.c, vr_pad.c). Included only there, after openxr.h.
#pragma once
const char* vrpad_Extension(void);                // of the Steam Frame's controllers
void vrpad_Begin(PFN_xrGetInstanceProcAddr get, XrInstance instance, XrSession session, int frame);   // frame: it is enabled
void vrpad_Update(int flying);                    // once a frame. flying: the buttons are the ship's, not a menu's
void vrpad_End(void);
// for the laser pointer. hand: 0 left, 1 right
int  vrpad_Aim(int hand, XrSpace space, XrTime time, XrPosef* pose);           // where it points (-z); 0: not known
f32  vrpad_Pull(int hand);                        // its trigger, 0..1
void vrpad_KeepTriggers(int on);                  // they are the pointer's: the gamepad's stay as if let go, until they are
