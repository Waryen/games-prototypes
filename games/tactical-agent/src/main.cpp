#include "game.hpp"
#include "test_harness.hpp"

#include <iostream>

static int runGame(int argc, char** argv) {
  LaunchOptions opt = parseArgs(argc, argv);
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | (opt.hidden ? FLAG_WINDOW_HIDDEN : 0));
  InitWindow(opt.width, opt.height, "Tactical Agent");
  SetExitKey(KEY_NULL);
  SetTargetFPS(60);

  Game game;
  game.init(opt.testMode);

  int code = 0;
  if (!opt.testScript.empty()) {
    code = runTestScript(game, opt);
  } else {
    int frames = 0;
    while (!WindowShouldClose() && !game.quitRequested()) {
      game.input().beginFrame();
      float dt = GetFrameTime();
      // Fixed-step simulation keeps movement stable.
      int steps = 0;
      float acc = dt;
      if (acc > 0.1f) acc = 0.1f;
      while (acc >= 1.0f / 60.0f && steps < 5) {
        game.update(1.0f / 60.0f);
        acc -= 1.0f / 60.0f;
        steps++;
      }
      if (steps == 0) game.update(dt);
      BeginDrawing();
      game.render();
      EndDrawing();
      game.tickAudio();
      game.input().endFrame();
      frames++;
      if (opt.maxFrames > 0 && frames >= opt.maxFrames) break;
    }
    if (!opt.dumpState.empty()) writeState(game, opt.dumpState);
    if (!opt.screenshot.empty()) writeScreenshot(opt.screenshot);
  }

  game.shutdown();
  CloseWindow();
  return code;
}

int main(int argc, char** argv) { return runGame(argc, argv); }

#if defined(_WIN32)
// GUI subsystem entry without including windows.h, which clashes with raylib names.
int __stdcall WinMain(void*, void*, char*, int) { return main(__argc, __argv); }
#endif
