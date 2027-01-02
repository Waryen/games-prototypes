#include "eng/text.hpp"

#include <cstring>
#include <unordered_map>

namespace eng {
namespace {

// Rows are separated by '/'. Row 0 is the top of capitals, row 6 the baseline,
// rows 7-8 are descenders.
struct Def {
  int code;
  const char* rows;
};
const Def kGlyphs[] = {
    {'A', ".##./#..#/#..#/####/#..#/#..#/#..#"},
    {'B', "###./#..#/#..#/###./#..#/#..#/###."},
    {'C', ".###/#.../#.../#.../#.../#.../.###"},
    {'D', "###./#..#/#..#/#..#/#..#/#..#/###."},
    {'E', "####/#.../#.../###./#.../#.../####"},
    {'F', "####/#.../#.../###./#.../#.../#..."},
    {'G', ".###/#.../#.../#.##/#..#/#..#/.###"},
    {'H', "#..#/#..#/#..#/####/#..#/#..#/#..#"},
    {'I', "#/#/#/#/#/#/#"},
    {'J', "...#/...#/...#/...#/...#/#..#/.##."},
    {'K', "#..#/#..#/#.#./##../#.#./#..#/#..#"},
    {'L', "#.../#.../#.../#.../#.../#.../####"},
    {'M', "#...#/##.##/#.#.#/#.#.#/#...#/#...#/#...#"},
    {'N', "#...#/##..#/#.#.#/#.#.#/#..##/#...#/#...#"},
    {'O', ".##./#..#/#..#/#..#/#..#/#..#/.##."},
    {'P', "###./#..#/#..#/###./#.../#.../#..."},
    {'Q', ".##./#..#/#..#/#..#/#..#/#.#./.#.#"},
    {'R', "###./#..#/#..#/###./#.#./#..#/#..#"},
    {'S', ".###/#.../#.../.##./...#/...#/###."},
    {'T', "#####/..#../..#../..#../..#../..#../..#.."},
    {'U', "#..#/#..#/#..#/#..#/#..#/#..#/.##."},
    {'V', "#...#/#...#/#...#/#...#/.#.#./.#.#./..#.."},
    {'W', "#...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#"},
    {'X', "#...#/#...#/.#.#./..#../.#.#./#...#/#...#"},
    {'Y', "#...#/#...#/.#.#./..#../..#../..#../..#.."},
    {'Z', "####/...#/..#./.#../#.../#.../####"},
    {'a', ".../.../.##./...#/.###/#..#/.###"},
    {'b', "#.../#.../###./#..#/#..#/#..#/###."},
    {'c', ".../.../.##/#../#../#../.##"},
    {'d', "...#/...#/.###/#..#/#..#/#..#/.###"},
    {'e', "..../..../.##./#..#/####/#.../.###"},
    {'f', ".##/#../###/#../#../#../#.."},
    {'g', "..../..../.###/#..#/#..#/.###/...#/.##."},
    {'h', "#.../#.../###./#..#/#..#/#..#/#..#"},
    {'i', "#/./#/#/#/#/#"},
    {'j', ".#/../.#/.#/.#/.#/.#/#."},
    {'k', "#.../#.../#..#/#.#./##../#.#./#..#"},
    {'l', "#./#./#./#./#./#./.#"},
    {'m', "...../...../####./#.#.#/#.#.#/#.#.#/#.#.#"},
    {'n', "..../..../###./#..#/#..#/#..#/#..#"},
    {'o', "..../..../.##./#..#/#..#/#..#/.##."},
    {'p', "..../..../###./#..#/#..#/###./#.../#..."},
    {'q', "..../..../.###/#..#/#..#/.###/...#/...#"},
    {'r', ".../.../#.#/##./#../#../#.."},
    {'s', "..../..../.###/#.../.##./...#/###."},
    {'t', ".#./.#./###/.#./.#./.#./.##"},
    {'u', "..../..../#..#/#..#/#..#/#..#/.###"},
    {'v', "...../...../#...#/#...#/.#.#./.#.#./..#.."},
    {'w', "...../...../#...#/#.#.#/#.#.#/#.#.#/.#.#."},
    {'x', "..../..../#..#/#..#/.##./#..#/#..#"},
    {'y', "..../..../#..#/#..#/#..#/.###/...#/.##."},
    {'z', "..../..../####/..#./.#../#.../####"},
    {'0', ".##./#..#/#..#/#..#/#..#/#..#/.##."},
    {'1', ".#./##./.#./.#./.#./.#./###"},
    {'2', ".##./#..#/...#/..#./.#../#.../####"},
    {'3', "###./...#/...#/.##./...#/...#/###."},
    {'4', "#..#/#..#/#..#/####/...#/...#/...#"},
    {'5', "####/#.../###./...#/...#/#..#/.##."},
    {'6', ".##./#.../#.../###./#..#/#..#/.##."},
    {'7', "####/...#/...#/..#./..#./.#../.#.."},
    {'8', ".##./#..#/#..#/.##./#..#/#..#/.##."},
    {'9', ".##./#..#/#..#/.###/...#/...#/.##."},
    {' ', "../../../../../../.."},
    {'.', "././././././#"},
    {',', "../../../../../../.#/#."},
    {':', "././#/./././#"},
    {';', "../../.#/../../../.#/#."},
    {'!', "#/#/#/#/#/./#"},
    {'?', ".##./#..#/...#/..#./.#../..../.#.."},
    {'\'', "#/#/././././."},
    {'"', "#.#/#.#/.../.../.../.../..."},
    {'-', ".../.../.../###/.../.../..."},
    {'_', "..../..../..../..../..../..../####"},
    {'+', "...../...../..#../..#../#####/..#../..#.."},
    {'=', "..../..../####/..../####/..../...."},
    {'/', "...#/...#/..#./..#./.#../.#../#..."},
    {'\\', "#.../#.../.#../.#../..#./..#./...#"},
    {'(', ".#/#./#./#./#./#./.#"},
    {')', "#./.#/.#/.#/.#/.#/#."},
    {'[', "##/#./#./#./#./#./##"},
    {']', "##/.#/.#/.#/.#/.#/##"},
    {'<', ".../..#/.#./#../.#./..#/..."},
    {'>', ".../#../.#./..#/.#./#../..."},
    {'*', "..../#.#./.#../#.#./..../..../...."},
    {'%', "##..#/##.#./...#./..#../.#.../.#.##/#..##"},
    {'&', ".##../#..#./#.#../.#.../#.#.#/#..#./.##.#"},
    {'#', ".#.#./#####/.#.#./.#.#./#####/.#.#./....."},
    {'|', "#/#/#/#/#/#/#"},
    {0x00B0, ".#./#.#/.#./.../.../.../..."},  // degree
    {0x00AB, "..../..../.#.#/#.#./.#.#/..../...."},
    {0x00BB, "..../..../#.#./.#.#/#.#./..../...."},
    {0x2019, "#/#/././././."},
    {0x2026, "...../...../...../...../...../...../#.#.#"},
    {0x2014, "...../...../...../#####/...../...../....."},
    {0x0153, "....../....../.##.#./#..#.#/#..###/#..#../.##.##"},
    {0x0131, "././#/#/#/#/#"},  // dotless i, base of î ï
    {0x25B6, "#.../##../###./####/###./##../#..."},
    {0x25BC, "...../...../#####/.###./..#../...../....."},
    {0x2588, "####/####/####/####/####/####/####"},
};

enum Accent { None, Grave, Acute, Circ, Diaer, Cedil };
struct Composite {
  int code, base;
  Accent accent;
};
const Composite kComposites[] = {
    {0xE0, 'a', Grave}, {0xE2, 'a', Circ},  {0xE7, 'c', Cedil},    {0xE8, 'e', Grave},    {0xE9, 'e', Acute},
    {0xEA, 'e', Circ},  {0xEB, 'e', Diaer}, {0xEE, 0x0131, Circ},  {0xEF, 0x0131, Diaer}, {0xF4, 'o', Circ},
    {0xF9, 'u', Grave}, {0xFB, 'u', Circ},  {0xFC, 'u', Diaer},    {0xC0, 'A', Grave},    {0xC2, 'A', Circ},
    {0xC7, 'C', Cedil}, {0xC8, 'E', Grave}, {0xC9, 'E', Acute},    {0xCA, 'E', Circ},     {0xCE, 'I', Circ},
    {0xD4, 'O', Circ},  {0xD9, 'U', Grave},
};

constexpr int kCellW = 7, kCellH = 12, kTop = 3;  // row 0 of a glyph sits at kTop in its cell

struct Glyph {
  bool px[kCellH][kCellW] = {};
  int w = 0;
  int slot = 0;
};

std::unordered_map<int, Glyph>& table() {
  static std::unordered_map<int, Glyph> t;
  if (!t.empty()) return t;
  int slot = 0;
  for (const Def& d : kGlyphs) {
    Glyph g;
    int x = 0, y = 0;
    for (const char* p = d.rows; *p; p++) {
      if (*p == '/') {
        x = 0;
        y++;
        continue;
      }
      if (*p == '#' && x < kCellW && y + kTop < kCellH) g.px[y + kTop][x] = true;
      if (++x > g.w) g.w = x;
    }
    g.slot = slot++;
    t[d.code] = g;
  }
  for (const Composite& c : kComposites) {
    Glyph g = t[c.base];
    if (g.w < 3) {  // room for the accent over a thin i
      for (auto& row : g.px) {
        row[1] = row[0];
        row[0] = false;
      }
      g.w = 3;
    }
    bool cap = c.base < 'a' && c.base != 0x0131;
    int y = cap ? kTop - 3 : kTop - 1;
    int m = (g.w - 1) / 2;
    switch (c.accent) {
      case Grave: g.px[y][m] = g.px[y + 1][m + 1] = true; break;
      case Acute: g.px[y][m + 1] = g.px[y + 1][m] = true; break;
      case Circ:
        g.px[y][m] = true;
        g.px[y + 1][m - 1] = g.px[y + 1][m + 1] = true;
        if (g.w == 4) g.px[y][m + 1] = true, g.px[y + 1][m + 1] = false, g.px[y + 1][m + 2] = true;
        break;
      case Diaer: g.px[y + 1][0] = g.px[y + 1][g.w - 1] = true; break;
      case Cedil: g.px[kTop + 7][m] = true; break;
      default: break;
    }
    g.slot = slot++;
    t[c.code] = g;
  }
  return t;
}

int decode(const char*& p) {
  unsigned char c = (unsigned char)*p++;
  if (c < 0x80) return c;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
  int code = c & (0x3F >> n);
  while (n-- && *p) code = (code << 6) | ((unsigned char)*p++ & 0x3F);
  return code;
}

const Glyph& glyph(int code) {
  auto& t = table();
  auto it = t.find(code);
  return it != t.end() ? it->second : t['?'];
}

Texture2D gAtlas{};
constexpr int kCols = 16;

}  // namespace

void initText() {
  auto& t = table();
  int rows = (int)t.size() / kCols + 1;
  Image img = GenImageColor(kCols * kCellW, rows * kCellH, BLANK);
  for (auto& [code, g] : t)
    for (int y = 0; y < kCellH; y++)
      for (int x = 0; x < kCellW; x++)
        if (g.px[y][x]) ImageDrawPixel(&img, (g.slot % kCols) * kCellW + x, (g.slot / kCols) * kCellH + y, WHITE);
  gAtlas = LoadTextureFromImage(img);
  SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);
  UnloadImage(img);
}

void shutdownText() {
  if (gAtlas.id) UnloadTexture(gAtlas);
  gAtlas = {};
}

int textWidth(const std::string& s, int scale, int spacing) {
  int w = 0;
  for (const char* p = s.c_str(); *p;) w += (glyph(decode(p)).w + spacing) * scale;
  return w > 0 ? w - spacing * scale : 0;
}

void drawText(const std::string& s, float x, float y, Color c, int scale, int spacing) {
  x = std::floor(x);
  y = std::floor(y);
  for (const char* p = s.c_str(); *p;) {
    const Glyph& g = glyph(decode(p));
    Rectangle src{(float)(g.slot % kCols) * kCellW, (float)(g.slot / kCols) * kCellH, (float)kCellW, (float)kCellH};
    Rectangle dst{x, y - kTop * scale, (float)kCellW * scale, (float)kCellH * scale};
    DrawTexturePro(gAtlas, src, dst, {0, 0}, 0, c);
    x += (g.w + spacing) * scale;
  }
}

void drawTextShadow(const std::string& s, float x, float y, Color c, Color sh, int scale) {
  drawText(s, x + scale, y + scale, sh, scale);
  drawText(s, x, y, c, scale);
}

void drawTextCentered(const std::string& s, float cx, float y, Color c, int scale, int spacing) {
  drawText(s, cx - textWidth(s, scale, spacing) * 0.5f, y, c, scale, spacing);
}

std::vector<std::string> wrapText(const std::string& s, int maxWidth) {
  std::vector<std::string> out;
  std::string line, word;
  auto flush = [&]() {
    if (word.empty()) return;
    std::string cand = line.empty() ? word : line + " " + word;
    if (textWidth(cand) > maxWidth && !line.empty()) {
      out.push_back(line);
      line = word;
    } else line = cand;
    word.clear();
  };
  for (char ch : s) {
    if (ch == ' ') flush();
    else if (ch == '\n') {
      flush();
      out.push_back(line);
      line.clear();
    } else word += ch;
  }
  flush();
  if (!line.empty()) out.push_back(line);
  return out;
}

int utf8Length(const std::string& s) {
  int n = 0;
  for (unsigned char c : s) n += (c & 0xC0) != 0x80;
  return n;
}

std::string utf8Prefix(const std::string& s, int chars) {
  size_t i = 0;
  while (i < s.size()) {
    if (((unsigned char)s[i] & 0xC0) != 0x80 && chars-- == 0) break;
    i++;
  }
  return s.substr(0, i);
}

void rasterText(const std::string& s, const std::function<void(int, int)>& plot) {
  int x = 0;
  for (const char* p = s.c_str(); *p;) {
    const Glyph& g = glyph(decode(p));
    for (int j = 0; j < kCellH; j++)
      for (int i = 0; i < g.w; i++)
        if (g.px[j][i]) plot(x + i, j - kTop);
    x += g.w + 1;
  }
}

}  // namespace eng
