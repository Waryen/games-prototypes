// raylib platform layer for iOS. raylib has none, so its core is compiled from here,
// unmodified, followed by the functions it expects from a platform.
// A phone has a single full-screen window: most window functions have nothing to do.
#include "rcore.c"

#include "ios_app.h"

static struct timespec startTime;

// ------------------------------------------------------------------ window
bool WindowShouldClose(void) { return !CORE.Window.ready || CORE.Window.shouldClose; }
void ToggleFullscreen(void) {}
void ToggleBorderlessWindowed(void) {}
void MaximizeWindow(void) {}
void MinimizeWindow(void) {}
void RestoreWindow(void) {}
void SetWindowState(unsigned int flags) { FLAG_SET(CORE.Window.flags, flags); }
void ClearWindowState(unsigned int flags) { FLAG_CLEAR(CORE.Window.flags, flags); }
void SetWindowIcon(Image image) { (void)image; }
void SetWindowIcons(Image* images, int count) { (void)images, (void)count; }
void SetWindowTitle(const char* title) { CORE.Window.title = title; }
void SetWindowPosition(int x, int y) { (void)x, (void)y; }
void SetWindowMonitor(int monitor) { (void)monitor; }
void SetWindowMinSize(int width, int height) { (void)width, (void)height; }
void SetWindowMaxSize(int width, int height) { (void)width, (void)height; }
void SetWindowSize(int width, int height) { (void)width, (void)height; }
void SetWindowOpacity(float opacity) { (void)opacity; }
void SetWindowFocused(void) {}
void* GetWindowHandle(void) { return NULL; }
Vector2 GetWindowPosition(void) { return (Vector2){0, 0}; }
Vector2 GetWindowScaleDPI(void) { return (Vector2){iosPixelScale(), iosPixelScale()}; }

int GetMonitorCount(void) { return 1; }
int GetCurrentMonitor(void) { return 0; }
int GetMonitorWidth(int monitor) { return (void)monitor, CORE.Window.screen.width; }
int GetMonitorHeight(int monitor) { return (void)monitor, CORE.Window.screen.height; }
int GetMonitorPhysicalWidth(int monitor) { return (void)monitor, 0; }
int GetMonitorPhysicalHeight(int monitor) { return (void)monitor, 0; }
int GetMonitorRefreshRate(int monitor) { return (void)monitor, 60; }
Vector2 GetMonitorPosition(int monitor) { return (void)monitor, (Vector2){0, 0}; }
const char* GetMonitorName(int monitor) { return (void)monitor, "iOS"; }

void SetClipboardText(const char* text) { (void)text; }
const char* GetClipboardText(void) { return NULL; }
Image GetClipboardImage(void) { return (Image){0}; }
void OpenURL(const char* url) { (void)url; }

static void resize(int width, int height) {
  CORE.Window.display.width = CORE.Window.screen.width = CORE.Window.render.width = width;
  CORE.Window.display.height = CORE.Window.screen.height = CORE.Window.render.height = height;
  CORE.Window.currentFbo = CORE.Window.render;
}

void SwapScreenBuffer(void) {
  int width = CORE.Window.screen.width, height = CORE.Window.screen.height;
  bool interrupted = iosPresent(FLAG_IS_SET(CORE.Window.flags, FLAG_VSYNC_HINT), &width, &height);
  // Unfocused for exactly one frame after an interruption, so the game can pause.
  if (interrupted) FLAG_SET(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED);
  else FLAG_CLEAR(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED);
  CORE.Window.resizedLastFrame = width != (int)CORE.Window.screen.width || height != (int)CORE.Window.screen.height;
  if (CORE.Window.resizedLastFrame) {
    resize(width, height);
    SetupViewport(width, height);
  }
}

// ------------------------------------------------------------------ input
void ShowCursor(void) {}
void HideCursor(void) {}
void EnableCursor(void) {}
void DisableCursor(void) {}
int SetGamepadMappings(const char* mappings) { return (void)mappings, 0; }
void SetGamepadVibration(int gamepad, float left, float right, float duration) { (void)gamepad, (void)left, (void)right, (void)duration; }
void SetMousePosition(int x, int y) { (void)x, (void)y; }
void SetMouseCursor(int cursor) { (void)cursor; }
const char* GetKeyName(int key) { return (void)key, ""; }

void PollInputEvents(void) {
  IosTouch t[MAX_TOUCH_POINTS];
  memcpy(CORE.Input.Touch.previousTouchState, CORE.Input.Touch.currentTouchState, sizeof CORE.Input.Touch.currentTouchState);
  int n = iosReadTouches(t, MAX_TOUCH_POINTS);
  CORE.Input.Touch.pointCount = n;
  for (int i = 0; i < MAX_TOUCH_POINTS; i++) {
    CORE.Input.Touch.currentTouchState[i] = i < n;
    if (i < n) {
      CORE.Input.Touch.pointId[i] = t[i].id;
      CORE.Input.Touch.position[i] = (Vector2){t[i].x, t[i].y};
    }
  }

  memcpy(CORE.Input.Gamepad.previousButtonState[0], CORE.Input.Gamepad.currentButtonState[0], MAX_GAMEPAD_BUTTONS);
  CORE.Input.Gamepad.ready[0] =
      iosReadGamepad(CORE.Input.Gamepad.currentButtonState[0], MAX_GAMEPAD_BUTTONS, CORE.Input.Gamepad.axisState[0], MAX_GAMEPAD_AXES);
  CORE.Input.Gamepad.axisCount[0] = CORE.Input.Gamepad.ready[0] ? 6 : 0;
}

// ------------------------------------------------------------------ life cycle
double GetTime(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (double)(now.tv_sec - startTime.tv_sec) + (double)(now.tv_nsec - startTime.tv_nsec) * 1e-9;
}

int InitPlatform(void) {
  int width = 0, height = 0;
  if (!iosCreateScreen(&width, &height)) {
    TRACELOG(LOG_WARNING, "DISPLAY: cannot create an OpenGL ES 3.0 context");
    return -1;
  }
  resize(width, height);
  FLAG_SET(CORE.Window.flags, FLAG_FULLSCREEN_MODE);
  CORE.Window.ready = true;
  rlLoadExtensions(NULL);
  clock_gettime(CLOCK_MONOTONIC, &startTime);
  InitTimer();
  CORE.Storage.basePath = GetWorkingDirectory();
  TRACELOG(LOG_INFO, "PLATFORM: IOS: Initialized successfully (%i x %i)", width, height);
  return 0;
}

void ClosePlatform(void) { iosDestroyScreen(); }
