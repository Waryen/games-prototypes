#include "test_harness.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static int keyFromName(const std::string& n) {
  std::string s = n;
  for (char& c : s) c = (char)std::toupper((unsigned char)c);
  if (s == "W" || s == "KEY_W") return KEY_W;
  if (s == "A" || s == "KEY_A") return KEY_A;
  if (s == "S" || s == "KEY_S") return KEY_S;
  if (s == "D" || s == "KEY_D") return KEY_D;
  if (s == "C" || s == "KEY_C") return KEY_C;
  if (s == "E" || s == "KEY_E") return KEY_E;
  if (s == "F" || s == "KEY_F") return KEY_F;
  if (s == "V" || s == "KEY_V") return KEY_V;
  if (s == "R" || s == "KEY_R") return KEY_R;
  if (s == "Q" || s == "KEY_Q") return KEY_Q;
  if (s == "M" || s == "KEY_M") return KEY_M;
  if (s == "SPACE" || s == "KEY_SPACE") return KEY_SPACE;
  if (s == "ENTER" || s == "KEY_ENTER") return KEY_ENTER;
  if (s == "TAB" || s == "KEY_TAB") return KEY_TAB;
  if (s == "ESC" || s == "ESCAPE" || s == "KEY_ESCAPE") return KEY_ESCAPE;
  if (s == "SHIFT" || s == "KEY_LEFT_SHIFT") return KEY_LEFT_SHIFT;
  if (s == "UP") return KEY_UP;
  if (s == "DOWN") return KEY_DOWN;
  if (s == "LEFT") return KEY_LEFT;
  if (s == "RIGHT") return KEY_RIGHT;
  return 0;
}

LaunchOptions parseArgs(int argc, char** argv) {
  LaunchOptions o;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : ""; };
    if (a == "--test") o.testMode = true;
    else if (a == "--hidden") o.hidden = true;
    else if (a == "--test-script") {
      o.testScript = next();
    } else if (a == "--dump-state") o.dumpState = next();
    else if (a == "--screenshot") o.screenshot = next();
    else if (a == "--frames") o.maxFrames = std::atoi(next().c_str());
    else if (a == "--width") o.width = std::atoi(next().c_str());
    else if (a == "--height") o.height = std::atoi(next().c_str());
    else if (a == "--skip-briefing") o.testMode = true;
  }
  return o;
}

void writeState(const Game& game, const std::string& path) {
  if (path.empty()) return;
  std::ofstream f(path);
  f << game.dumpState();
}

void writeScreenshot(const std::string& path) {
  if (path.empty()) return;
  TakeScreenshot(path.c_str());
}

static std::string field(const std::string& dump, const std::string& key) {
  std::istringstream in(dump);
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind(key + " ", 0) == 0) return line.substr(key.size() + 1);
    if (line == key) return "";
  }
  return "";
}

int runTestScript(Game& game, const LaunchOptions& opt) {
  std::ifstream in(opt.testScript);
  if (!in) {
    std::cerr << "cannot open test script " << opt.testScript << "\n";
    return 2;
  }
  game.input().setVirtual(true);
  std::string line;
  int lineNo = 0;
  auto tick = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      game.input().beginFrame();
      game.update(1.0f / 60.0f);
      BeginDrawing();
      game.render();
      EndDrawing();
      game.tickAudio();
      game.input().endFrame();
    }
  };

  while (std::getline(in, line)) {
    lineNo++;
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ls(line);
    std::string cmd;
    ls >> cmd;
    if (cmd == "frames" || cmd == "wait") {
      int n = 1;
      ls >> n;
      tick(n);
    } else if (cmd == "key") {
      std::string name;
      ls >> name;
      int k = keyFromName(name);
      game.input().injectPress(k);
      tick(2);
      game.input().injectDown(k, false);
      tick(1);
    } else if (cmd == "keydown") {
      std::string name;
      ls >> name;
      game.input().injectDown(keyFromName(name), true);
    } else if (cmd == "keyup") {
      std::string name;
      ls >> name;
      game.input().injectDown(keyFromName(name), false);
    } else if (cmd == "hold") {
      std::string name;
      int n = 1;
      ls >> name >> n;
      int k = keyFromName(name);
      game.input().injectDown(k, true);
      tick(n);
      game.input().injectDown(k, false);
      tick(1);
    } else if (cmd == "screenshot") {
      std::string path;
      ls >> path;
      tick(1);
      writeScreenshot(path);
    } else if (cmd == "dump") {
      std::string path;
      ls >> path;
      writeState(game, path);
    } else if (cmd == "closeup") {
      std::string who;
      ls >> who;
      game.closeupCamera(who == "guard");
      tick(2);
    } else if (cmd == "skip_briefing") {
      game.skipBriefing();
    } else if (cmd == "set_player") {
      float x, z, yaw = 0;
      ls >> x >> z >> yaw;
      game.setPlayer(x, z, yaw);
    } else if (cmd == "set_guard") {
      std::string id;
      float x, z, yaw = 0;
      ls >> id >> x >> z >> yaw;
      game.setGuard(id, x, z, yaw);
    } else if (cmd == "freeze_guard") {
      std::string id;
      ls >> id;
      game.freezeGuard(id);
    } else if (cmd == "teleport_bomb") {
      game.teleportToBomb();
    } else if (cmd == "neutralize") {
      game.neutralizeGuards();
    } else if (cmd == "damage") {
      float n = 0;
      ls >> n;
      game.damage(n);
    } else if (cmd == "assert_mode") {
      std::string want;
      ls >> want;
      std::string got = field(game.dumpState(), "mode");
      if (got != want) {
        std::cerr << "line " << lineNo << ": mode " << got << " != " << want << "\n";
        return 1;
      }
    } else if (cmd == "assert_phase") {
      std::string want;
      ls >> want;
      std::string got = field(game.dumpState(), "phase");
      if (got != want) {
        std::cerr << "line " << lineNo << ": phase " << got << " != " << want << "\n";
        return 1;
      }
    } else if (cmd == "assert_ammo") {
      int want = 0;
      ls >> want;
      if (game.player().ammo != want) {
        std::cerr << "line " << lineNo << ": ammo " << game.player().ammo << " != " << want << "\n";
        return 1;
      }
    } else if (cmd == "assert_ammo_lt") {
      int want = 0;
      ls >> want;
      if (!(game.player().ammo < want)) {
        std::cerr << "line " << lineNo << ": ammo " << game.player().ammo << " not < " << want << "\n";
        return 1;
      }
    } else if (cmd == "assert_player_x_gt") {
      float want = 0;
      ls >> want;
      if (!(game.player().pos.x > want)) {
        std::cerr << "line " << lineNo << ": player x " << game.player().pos.x << " not > " << want << "\n";
        return 1;
      }
    } else if (cmd == "assert_guard_sees") {
      std::string id;
      ls >> id;
      bool ok = false;
      for (const auto& g : game.guards()) {
        if (g.id == id && (g.state == GuardState::Suspicious || g.state == GuardState::Alert ||
                           g.state == GuardState::Search))
          ok = true;
      }
      if (!ok) {
        std::cerr << "line " << lineNo << ": guard " << id << " did not detect player\n";
        std::cerr << game.dumpState();
        return 1;
      }
    } else if (cmd == "assert_phase_in") {
      std::string a, b, c;
      ls >> a >> b >> c;
      std::string got = field(game.dumpState(), "phase");
      if (got != a && got != b && got != c) {
        std::cerr << "line " << lineNo << ": phase " << got << " not in set\n";
        return 1;
      }
    } else if (cmd == "echo") {
      std::string rest;
      std::getline(ls, rest);
      std::cout << rest << "\n";
    } else {
      std::cerr << "unknown command '" << cmd << "' at line " << lineNo << "\n";
      return 2;
    }
  }
  if (!opt.dumpState.empty()) writeState(game, opt.dumpState);
  if (!opt.screenshot.empty()) writeScreenshot(opt.screenshot);
  return 0;
}
