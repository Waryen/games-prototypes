#include "engine/engine.hpp"

#include <cstring>
#include <string>

namespace eng {

void hudRect(int x, int y, int w, int h, Color c) { DrawRectangle(x, y, w, h, c); }

void hudRectLines(int x, int y, int w, int h, Color c) { DrawRectangleLines(x, y, w, h, c); }

void hudText(const char* text, int x, int y, int size, Color c) { DrawText(text, x, y, size, c); }

int hudTextWidth(const char* text, int size) { return MeasureText(text, size); }

void hudTextCenter(const char* text, int cx, int y, int size, Color c) {
  hudText(text, cx - hudTextWidth(text, size) / 2, y, size, c);
}

int hudWrap(const char* text, int x, int y, int maxW, int size, int lineH, Color c) {
  std::string src = text ? text : "";
  std::string line;
  int yy = y;
  size_t i = 0;
  while (i <= src.size()) {
    size_t sp = src.find(' ', i);
    if (sp == std::string::npos) sp = src.size();
    std::string word = src.substr(i, sp - i);
    std::string test = line.empty() ? word : line + " " + word;
    if (!line.empty() && hudTextWidth(test.c_str(), size) > maxW - 8) {
      hudText(line.c_str(), x, yy, size, c);
      yy += lineH;
      line = word;
    } else {
      line = test;
    }
    if (sp == src.size()) break;
    i = sp + 1;
  }
  if (!line.empty()) {
    hudText(line.c_str(), x, yy, size, c);
    yy += lineH;
  }
  return yy;
}

}  // namespace eng
