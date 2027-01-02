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

extern const std::vector<Line> kBriefing;
extern const std::vector<Line> kDebrief;
extern const std::vector<Line> kRoomAdvice;
extern const std::vector<std::pair<std::string, std::string>> kControls;
const char* faceName(Face f);
