#include <cstdio>
#include <cstring>
#include <string>

#include "game.hpp"
#include "test_runner.hpp"

namespace {

void usage() {
  std::puts(
      "tactical-agent [options]\n"
      "  --fullscreen            start in borderless full screen\n"
      "  --crt                   start with the CRT effect\n"
      "  --no-audio              do not open the sound device\n"
      "  --level FILE            load another level file\n"
      "  --test-script FILE      replay a scripted session, then exit with 0 (pass) or 1 (fail)\n"
      "  --out DIR               where the test script writes screenshots and state dumps\n"
      "  --export-audio DIR      write every synthesized sound as WAV, then exit");
}

}  // namespace

int main(int argc, char** argv) {
  Game::Options opt;
  std::string script, out, wavDir;
  bool fullscreen = false, crt = false;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
    if (a == "--test-script") script = next();
    else if (a == "--out") out = next();
    else if (a == "--level") opt.levelFile = next();
    else if (a == "--no-audio") opt.audio = false;
    else if (a == "--fullscreen") fullscreen = true;
    else if (a == "--crt") crt = true;
    else if (a == "--export-audio") wavDir = next();
    else {
      usage();
      return a == "--help" ? 0 : 2;
    }
  }
  SetTraceLogLevel(script.empty() && wavDir.empty() ? LOG_WARNING : LOG_INFO);
  if (!wavDir.empty()) {
    SoundBank::exportAll(wavDir);
    return 0;
  }
  if (!script.empty()) {
    opt.audio = false;
    SetTraceLogLevel(LOG_WARNING);
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | (script.empty() ? FLAG_VSYNC_HINT : 0));
  InitWindow(960, 720, "Tactical Agent");
  if (!IsWindowReady()) {
    std::fprintf(stderr, "cannot create an OpenGL 3.3 window\n");
    return 3;
  }
  SetWindowMinSize(320, 240);
  SetExitKey(KEY_NULL);
  if (script.empty()) {
    // Largest 4:3 window that fits comfortably on the monitor.
    int k = 2, mw = GetMonitorWidth(GetCurrentMonitor()), mh = GetMonitorHeight(GetCurrentMonitor());
    while (320 * (k + 1) <= mw * 0.9f && 240 * (k + 1) <= mh * 0.85f) k++;
    SetWindowSize(320 * k, 240 * k);
    SetWindowPosition((mw - 320 * k) / 2, (mh - 240 * k) / 2);
    SetTargetFPS(60);
  }

  static Game game;
  std::string error;
  if (!game.init(opt, error)) {
    std::fprintf(stderr, "initialisation failed: %s\n", error.c_str());
    TraceLog(LOG_ERROR, "initialisation failed: %s", error.c_str());
    CloseWindow();
    return 4;
  }
  game.renderer().setCrt(crt);
  if (fullscreen) ToggleBorderlessWindowed();

  int code = 0;
  if (!script.empty()) code = runTestScript(game, script, out);
  else {
    eng::FixedLoop loop(60);
    bool captured = false;
    while (!WindowShouldClose() && !game.wantsQuit()) {
      if (IsKeyPressed(KEY_F11) || (IsKeyPressed(KEY_ENTER) && IsKeyDown(KEY_LEFT_ALT))) ToggleBorderlessWindowed();
      // The mouse only steers the first person view.
      bool look = game.query("firstperson") > 0 && game.queryText("mode") == "play";
      if (look != captured) {
        captured = look;
        if (look) DisableCursor();
        else EnableCursor();
      }
      game.input().poll();
      loop.advance(GetFrameTime(), [&](float dt) { game.step(dt); });
      game.draw();
    }
  }
  game.shutdown();
  CloseWindow();
  return code;
}
