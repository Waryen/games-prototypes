#include "engine/engine.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace eng {

static Font gFont{};
static bool gFontReady = false;

// 5x7 glyphs for ASCII 32..90, packed as 7 rows of 5 bits.
static const unsigned char FONT5X7[][7] = {
    {0, 0, 0, 0, 0, 0, 0},          // space
    {4, 4, 4, 4, 0, 4, 0},          // !
    {10, 10, 0, 0, 0, 0, 0},        // "
    {10, 31, 10, 31, 10, 0, 0},     // #
    {4, 15, 20, 14, 5, 30, 4},      // $
    {24, 25, 2, 4, 8, 19, 3},       // %
    {8, 20, 8, 21, 18, 13, 0},      // &
    {4, 4, 0, 0, 0, 0, 0},          // '
    {2, 4, 8, 8, 8, 4, 2},          // (
    {8, 4, 2, 2, 2, 4, 8},          // )
    {0, 10, 4, 31, 4, 10, 0},       // *
    {0, 4, 4, 31, 4, 4, 0},         // +
    {0, 0, 0, 0, 4, 4, 8},          // ,
    {0, 0, 0, 31, 0, 0, 0},         // -
    {0, 0, 0, 0, 0, 4, 0},          // .
    {1, 2, 4, 8, 16, 0, 0},         // /
    {14, 17, 19, 21, 25, 14, 0},    // 0
    {4, 12, 4, 4, 4, 14, 0},        // 1
    {14, 17, 1, 6, 8, 31, 0},       // 2
    {14, 17, 6, 1, 17, 14, 0},      // 3
    {2, 6, 10, 18, 31, 2, 0},       // 4
    {31, 16, 30, 1, 17, 14, 0},     // 5
    {6, 8, 30, 17, 17, 14, 0},      // 6
    {31, 1, 2, 4, 8, 8, 0},         // 7
    {14, 17, 14, 17, 17, 14, 0},    // 8
    {14, 17, 17, 15, 1, 12, 0},     // 9
    {0, 4, 0, 0, 4, 0, 0},          // :
    {0, 4, 0, 0, 4, 4, 8},          // ;
    {2, 4, 8, 4, 2, 0, 0},          // <
    {0, 0, 31, 0, 31, 0, 0},        // =
    {8, 4, 2, 4, 8, 0, 0},          // >
    {14, 17, 2, 4, 0, 4, 0},        // ?
    {14, 17, 23, 21, 23, 16, 14},   // @
    {14, 17, 17, 31, 17, 17, 0},    // A
    {30, 17, 30, 17, 17, 30, 0},    // B
    {14, 17, 16, 16, 17, 14, 0},    // C
    {30, 17, 17, 17, 17, 30, 0},    // D
    {31, 16, 30, 16, 16, 31, 0},    // E
    {31, 16, 30, 16, 16, 16, 0},    // F
    {14, 17, 16, 19, 17, 14, 0},    // G
    {17, 17, 31, 17, 17, 17, 0},    // H
    {14, 4, 4, 4, 4, 14, 0},        // I
    {1, 1, 1, 1, 17, 14, 0},        // J
    {17, 18, 28, 18, 17, 17, 0},    // K
    {16, 16, 16, 16, 16, 31, 0},    // L
    {17, 27, 21, 17, 17, 17, 0},    // M
    {17, 25, 21, 19, 17, 17, 0},    // N
    {14, 17, 17, 17, 17, 14, 0},    // O
    {30, 17, 17, 30, 16, 16, 0},    // P
    {14, 17, 17, 21, 18, 13, 0},    // Q
    {30, 17, 17, 30, 18, 17, 0},    // R
    {14, 17, 8, 2, 17, 14, 0},      // S
    {31, 4, 4, 4, 4, 4, 0},         // T
    {17, 17, 17, 17, 17, 14, 0},    // U
    {17, 17, 17, 17, 10, 4, 0},     // V
    {17, 17, 17, 21, 21, 10, 0},    // W
    {17, 10, 4, 4, 10, 17, 0},      // X
    {17, 10, 4, 4, 4, 4, 0},        // Y
    {31, 2, 4, 8, 16, 31, 0},       // Z
};

void hudInit() {
  const int gw = 6, gh = 8, cols = 16, rows = 6;
  Image img = GenImageColor(cols * gw, rows * gh, BLANK);
  for (int i = 0; i < 59; i++) {
    int cx = (i % cols) * gw;
    int cy = (i / cols) * gh;
    for (int y = 0; y < 7; y++) {
      unsigned char bits = FONT5X7[i][y];
      for (int x = 0; x < 5; x++) {
        if (bits & (1 << (4 - x))) ImageDrawPixel(&img, cx + x, cy + y, WHITE);
      }
    }
  }
  gFont = LoadFontFromImage(img, MAGENTA, 32);
  // LoadFontFromImage uses a color key; rebuild more reliably from the image as a texture font.
  UnloadFont(gFont);
  // Fallback: keep default font if custom load is awkward; we draw glyphs ourselves below.
  UnloadImage(img);
  gFontReady = true;
}

void hudShutdown() {
  if (gFont.texture.id) UnloadFont(gFont);
  gFontReady = false;
}

void hudRect(int x, int y, int w, int h, Color c) { DrawRectangle(x, y, w, h, c); }
void hudRectLines(int x, int y, int w, int h, Color c) { DrawRectangleLines(x, y, w, h, c); }

static void drawGlyph(char ch, int x, int y, int scale, Color c) {
  unsigned char u = (unsigned char)ch;
  if (u >= 'a' && u <= 'z') u = (unsigned char)(u - 32);
  int idx = 0;
  if (u >= 32 && u <= 90) idx = u - 32;
  else idx = '?' - 32;
  const unsigned char* g = FONT5X7[idx];
  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 5; col++) {
      if (g[row] & (1 << (4 - col))) DrawRectangle(x + col * scale, y + row * scale, scale, scale, c);
    }
  }
}

void hudText(const char* text, int x, int y, int size, Color c) {
  int scale = std::max(1, size / 8);
  int cx = x;
  for (const char* p = text; p && *p; p++) {
    if (*p == '\n') {
      cx = x;
      y += 8 * scale;
      continue;
    }
    drawGlyph(*p, cx, y, scale, c);
    cx += 6 * scale;
  }
  (void)gFontReady;
}

int hudTextWidth(const char* text, int size) {
  int scale = std::max(1, size / 8);
  return (int)std::strlen(text ? text : "") * 6 * scale;
}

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
    if (!line.empty() && hudTextWidth(test.c_str(), size) > maxW) {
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
