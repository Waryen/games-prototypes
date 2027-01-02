// Written content: briefing, debriefing and radio advice.
#pragma once

#include <string>
#include <vector>

#include "portraits.hpp"

struct Line {
  Face who;
  std::string text;
  std::string key;  // room name for radio advice, "controls" for the key table
};

extern std::vector<Line> kBriefing;
extern const std::vector<Line> kDebrief;
extern std::vector<Line> kRoomAdvice;
extern std::vector<std::pair<std::string, std::string>> kControls;
extern const std::vector<std::string> kTouchTips;
// Names the keys, or the on-screen buttons. Call once before showing any text.
void adaptScript(bool touch);
const char* faceName(Face f);
