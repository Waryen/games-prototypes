#include <cstdio>
#include <cstring>
#include <string>

#include "game.hpp"
#include "test_runner.hpp"

// On iOS the engine owns main(): it starts UIKit, then calls this on the game thread.
#if defined(ENG_PLATFORM_IOS)
extern "C" int engineMain(int argc, char** argv);
#define main engineMain
constexpr bool kPhone = true;
#else
constexpr bool kPhone = false;
#endif

namespace {

void usage() {
  std::puts(
      "tactical-agent [options]\n"
      "  --fullscreen            start in borderless full screen\n"
      "  --crt                   start with the CRT effect\n"
      "  --touch                 show the on-screen controls (the mouse is a finger)\n"
      "  --size WxH              window size, for instance 852x393 for a phone\n"
      "  --no-audio              do not open the sound device\n"
      "  --level FILE            load another level file\n"
      "  --test-script FILE      replay a scripted session, then exit with 0 (pass) or 1 (fail)\n"
      "  --out DIR               where the test script writes screenshots and state dumps\n"
      "  --export-icon FILE      draw the application icon as a PNG, then exit\n"
      "  --export-audio DIR      write every synthesized sound as WAV, then exit");
}

}  // namespace

int main(int argc, char** argv) {
  Game::Options opt;
  std::string script, out, wavDir, icon;
  bool fullscreen = false, crt = false;
  int width = 0, height = 0;
  opt.touch = kPhone;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
    if (a == "--test-script") script = next();
    else if (a == "--out") out = next();
    else if (a == "--level") opt.levelFile = next();
    else if (a == "--no-audio") opt.audio = false;
    else if (a == "--fullscreen") fullscreen = true;
    else if (a == "--crt") crt = true;
    else if (a == "--touch") opt.touch = true;
    else if (a == "--size") std::sscanf(next().c_str(), "%dx%d", &width, &height);
    else if (a == "--export-icon") icon = next();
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
    opt.audio = opt.touch = false;  // scripts turn the touch screen on themselves
    SetTraceLogLevel(LOG_WARNING);
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | (script.empty() ? FLAG_VSYNC_HINT : 0));
  InitWindow(width > 0 ? width : 960, height > 0 ? height : 720, "Tactical Agent");
  if (!IsWindowReady()) {
    std::fprintf(stderr, "cannot create an OpenGL window\n");
    return 3;
  }
  SetWindowMinSize(320, 240);
  SetExitKey(KEY_NULL);
  if (script.empty() && !kPhone && width <= 0) {
    // Largest 4:3 window that fits comfortably on the monitor.
    int k = 2, mw = GetMonitorWidth(GetCurrentMonitor()), mh = GetMonitorHeight(GetCurrentMonitor());
    while (320 * (k + 1) <= mw * 0.9f && 240 * (k + 1) <= mh * 0.85f) k++;
    SetWindowSize(320 * k, 240 * k);
    SetWindowPosition((mw - 320 * k) / 2, (mh - 240 * k) / 2);
  }
  if (script.empty() && !kPhone) SetTargetFPS(60);  // phones wait for the display instead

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
  if (!icon.empty()) code = game.exportIcon(icon) ? 0 : 1;
  else if (!script.empty()) code = runTestScript(game, script, out);
  else {
    eng::FixedLoop loop(60);
    bool captured = false;
    while (!WindowShouldClose() && !game.wantsQuit()) {
      if (IsKeyPressed(KEY_F11) || (IsKeyPressed(KEY_ENTER) && IsKeyDown(KEY_LEFT_ALT))) ToggleBorderlessWindowed();
      // The mouse only steers the first person view.
      bool look = !opt.touch && game.query("firstperson") > 0 && game.queryText("mode") == "play";
      if (look != captured) {
        captured = look;
        if (look) DisableCursor();
        else EnableCursor();
      }
      if (kPhone && !IsWindowFocused()) game.suspend();
      game.poll(GetFrameTime());
      loop.advance(GetFrameTime(), [&](float dt) { game.step(dt); });
      game.draw();
    }
  }
  game.shutdown();
  CloseWindow();
  return code;
}
