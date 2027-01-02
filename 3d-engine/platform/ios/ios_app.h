// Contract between the UIKit side (ios_app.m, main thread) and the raylib side
// (rcore_ios.c, game thread).
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Provided by the game: its usual blocking main(), run on a thread of its own because
// UIKit owns the main one. Returning ends the process with that code.
int engineMain(int argc, char** argv);

typedef struct {
  int id;
  float x, y;  // pixels
} IosTouch;

// Game thread. Creates the OpenGL ES context and the screen framebuffer.
bool iosCreateScreen(int* width, int* height);
void iosDestroyScreen(void);
// Shows the picture, then waits for the next display refresh if asked. Blocks for as long
// as the application is inactive, since OpenGL is forbidden in the background.
// Returns true when that happened. Width and height follow the window.
bool iosPresent(bool vsync, int* width, int* height);
int iosReadTouches(IosTouch* out, int max);
// Buttons are indexed by raylib's GamepadButton, axes by GamepadAxis.
bool iosReadGamepad(char* buttons, int buttonCount, float* axes, int axisCount);

// Any thread.
float iosPixelScale(void);
void iosSafeArea(float leftTopRightBottom[4]);

// raudio_ios.m
void iosAudioSuspend(void);
void iosAudioResume(void);

#ifdef __cplusplus
}
#endif
