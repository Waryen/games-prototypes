#pragma once

#include "game.hpp"

#include <string>

struct LaunchOptions {
  bool testMode = false;
  bool hidden = false;
  int width = 960;
  int height = 720;
  std::string testScript;
  std::string dumpState;
  std::string screenshot;
  int maxFrames = 0;
};

LaunchOptions parseArgs(int argc, char** argv);
int runTestScript(Game& game, const LaunchOptions& opt);
void writeState(const Game& game, const std::string& path);
void writeScreenshot(const std::string& path);
