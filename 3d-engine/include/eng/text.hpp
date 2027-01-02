// Built-in proportional pixel font (defined in source, accents included) and 2D helpers
// meant for the 320x240 HUD target. Strings are UTF-8.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "eng/math.hpp"

namespace eng {

constexpr int kFontHeight = 7;   // cap height
constexpr int kLineHeight = 11;  // accents + descenders

void initText();
void shutdownText();
int textWidth(const std::string& s, int scale = 1, int spacing = 1);
void drawText(const std::string& s, float x, float y, Color c, int scale = 1, int spacing = 1);
void drawTextShadow(const std::string& s, float x, float y, Color c, Color shadow = {0, 0, 0, 220}, int scale = 1);
void drawTextCentered(const std::string& s, float cx, float y, Color c, int scale = 1, int spacing = 1);
std::vector<std::string> wrapText(const std::string& s, int maxWidth);
int utf8Length(const std::string& s);
std::string utf8Prefix(const std::string& s, int chars);

// Calls plot(x, y) for every lit pixel. Used to stamp text in textures.
void rasterText(const std::string& s, const std::function<void(int, int)>& plot);

}  // namespace eng
