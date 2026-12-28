// Native Linux build: the window as bgfx needs it. Returns 1 for Wayland, 0 for X11.
#pragma once
void modern_Pause(int on);   // Android, modern_dev.c: the window goes away (1), there is a new one (0)
int linux_NativeWindow(void** display, void** window);
int linux_Fast(void);           // RE_FAST, linux.h
void linux_FastFrame(void);
