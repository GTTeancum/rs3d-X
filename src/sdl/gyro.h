// RE_SDL with RE_ENHANCEMENTS: steering with the motion sensor (gyro) of a pad, the Steam Deck or a phone (sdl/gyro.c).
#pragma once

#if defined(RE_SDL) && defined(RE_ENHANCEMENTS)
#define RE_GYRO

enum { GYRO_OFF, GYRO_LOW, GYRO_MID, GYRO_HIGH, GYRO_STRENGTHS };
// When it steers. Held: the left stick, clicked; paddle: any button on the back of the pad. The numbers are saved.
enum { GYRO_ALWAYS, GYRO_HELD, GYRO_NOT_HELD, GYRO_PADDLE, GYRO_NOT_PADDLE, GYRO_WHENS };

void gyro_Start(void);                                         // before SDL looks for pads
int  gyro_HiddenBySteam(unsigned id);   // a pad not for the game, only for its gyro
void gyro_Poll(void* device);                                  // the selected pad (sdl/input.c), each time the game reads it
void gyro_Steer(float dt, float maxTurn, float maxPitch, float* turn, float* pitch);   // degrees a second: right, nose up

// the joystick page
int  gyro_Strength(void);
int  gyro_When(void);
void gyro_Next(int when);                                      // 0: the next strength, 1: the next GYRO_ALWAYS ...
int  gyro_NeedsRestart(void);

// sdl/input.c
struct SDL_Gamepad* sdl_DevicePad(void* device);               // NULL: a joystick that is no pad
#endif
