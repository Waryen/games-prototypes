// Scripted sessions: drive the real game with virtual keys, assert on its state and export
// screenshots. See e2e/README.md for the commands.
#pragma once

#include <string>

class Game;
// Returns the process exit code: 0 = every check passed.
int runTestScript(Game& game, const std::string& path, const std::string& outDir);
