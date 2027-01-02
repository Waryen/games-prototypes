#include "assets.hpp"

#include <vector>

using namespace eng;

namespace {

Color grey(int v, int a = 255) { return {(unsigned char)v, (unsigned char)v, (unsigned char)v, (unsigned char)a}; }

void rivets(Canvas& c, int x0, int y0, int w, int h, int step, Color l, Color d) {
  for (int y = y0; y < y0 + h; y += step)
    for (int x = x0; x < x0 + w; x += step) {
      c.rect(x, y, 2, 2, l);
      c.rect(x + 1, y + 1, 1, 1, d);
    }
}

Canvas wornMetal(int w, int h, Color base, uint32_t seed, float rust) {
  Canvas c(w, h, base);
  c.shade([&](int x, int y, Color o) {
    return mulColor(o, 0.82f + 0.36f * tileFbm((float)x / w, (float)y / h, 4, 4, seed));
  });
  if (rust > 0) c.stains({98, 54, 28, 255}, 0.56f, rust, 5, seed + 3);
  c.noise(0.06f, seed + 9);
  return c;
}

Canvas concreteBase(int w, int h, Color base, uint32_t seed) {
  Canvas c(w, h, base);
  c.shade([&](int x, int y, Color o) {
    float n = tileFbm((float)x / w, (float)y / h, 3, 5, seed);
    return mulColor(o, 0.76f + 0.48f * n);
  });
  c.stains(mulColor(base, 0.45f), 0.58f, 0.7f, 4, seed + 5);
  c.noise(0.07f, seed + 2);
  return c;
}

Canvas hazardStripes(int w, int h, int band) {
  Canvas c(w, h, {196, 158, 34, 255});
  c.shade([&](int x, int y, Color o) { return ((x + y) / band) & 1 ? Color{32, 30, 28, 255} : o; });
  c.stains({70, 60, 44, 255}, 0.55f, 0.8f, 5, 71);
  c.noise(0.10f, 72);
  return c;
}

Texture2D radial(int size, const std::function<Color(float)>& fn) {
  Canvas c(size, size, BLANK);
  float h = (size - 1) * 0.5f;
  c.shade([&](int x, int y, Color) { return fn(std::sqrt((x - h) * (x - h) + (y - h) * (y - h)) / h); });
  return c.upload(false);
}

}  // namespace

void Assets::build() {
  // ------------------------------------------------------------------ floors
  {
    Canvas c = concreteBase(64, 64, {112, 114, 110, 255}, 3);
    c.frame(0, 0, 64, 64, grey(140), grey(44));
    c.rect(0, 0, 64, 1, grey(50)).rect(0, 0, 1, 64, grey(50));
    c.line(12, 20, 22, 27, grey(62)).line(22, 27, 25, 38, grey(62)).line(22, 27, 31, 25, grey(70));
    c.stains({52, 48, 42, 255}, 0.62f, 0.7f, 3, 12);
    slab = c.quantize(20).upload();
  }
  {
    Canvas c = wornMetal(64, 64, {96, 104, 108, 255}, 21, 0.35f);
    for (int y = 0; y < 64; y += 8)
      for (int x = 0; x < 64; x += 8) {
        bool f = ((x + y) / 8) & 1;
        for (int i = 0; i < 4; i++) {
          int px = x + 2 + i, py = f ? y + 2 + i : y + 5 - i;
          c.rect(px, py, 1, 1, {158, 168, 170, 255});
          c.rect(px, py + 1, 1, 1, {56, 62, 66, 255});
        }
      }
    c.frame(0, 0, 64, 64, {130, 138, 140, 255}, {34, 38, 42, 255});
    rivets(c, 3, 3, 60, 60, 56, {160, 164, 160, 255}, {40, 40, 44, 255});
    plate = c.quantize(20).upload();
  }
  {
    Canvas c(64, 64, {104, 122, 124, 255});
    for (int y = 0; y < 2; y++)
      for (int x = 0; x < 2; x++) {
        c.rect(x * 32, y * 32, 32, 32, (x + y) & 1 ? Color{88, 104, 108, 255} : Color{118, 136, 138, 255});
        c.frame(x * 32, y * 32, 32, 32, {146, 160, 160, 255}, {48, 58, 60, 255});
      }
    c.stains({60, 64, 58, 255}, 0.57f, 0.6f, 4, 33).noise(0.05f, 34);
    tile = c.quantize(18).upload();
  }
  {
    Canvas c(32, 32, BLANK);
    for (int i = 0; i < 32; i += 8) {
      c.rect(0, i, 32, 2, {124, 132, 134, 255});
      c.rect(0, i + 2, 32, 1, {50, 54, 58, 255});
      c.rect(i, 0, 2, 32, {104, 112, 116, 255});
      c.rect(i + 2, 0, 1, 32, {42, 46, 50, 255});
    }
    c.rect(0, 0, 32, 2, {150, 156, 154, 255});
    grate = c.upload();
  }
  hazard = hazardStripes(32, 32, 8).quantize(12).upload();
  {
    Canvas c = concreteBase(64, 64, {112, 114, 110, 255}, 3);
    c.rect(0, 24, 64, 14, {190, 154, 40, 255});
    c.stains({96, 92, 84, 255}, 0.5f, 0.9f, 7, 15).noise(0.08f, 16);
    mark = c.quantize(20).upload();
  }
  {
    Canvas c = wornMetal(64, 64, {64, 70, 74, 255}, 41, 0.3f);
    for (int x = 0; x < 64; x += 16) c.rect(x, 0, 2, 64, {34, 38, 42, 255}).rect(x + 2, 0, 1, 64, {92, 98, 100, 255});
    c.rect(0, 30, 64, 4, {44, 48, 52, 255});
    ceiling = c.quantize(14).upload();
  }
  {
    Canvas c = wornMetal(64, 64, {112, 120, 124, 255}, 51, 0.25f);
    c.frame(0, 0, 64, 64, {168, 174, 172, 255}, {40, 44, 48, 255}).frame(2, 2, 60, 60, {70, 76, 80, 255}, {140, 146, 146, 255});
    rivets(c, 5, 5, 58, 3, 13, {176, 180, 176, 255}, {50, 52, 56, 255});
    rivets(c, 5, 57, 58, 3, 13, {176, 180, 176, 255}, {50, 52, 56, 255});
    duct = c.quantize(18).upload();
  }
  {
    Canvas c(16, 16, {11, 15, 18, 255});
    c.noise(0.25f, 2);
    cap = c.upload();
  }

  // ------------------------------------------------------------------- walls
  auto make = [](Canvas& lo, Canvas& hi) { return WallStyle{lo.quantize(20).upload(), hi.quantize(20).upload()}; };
  {
    Canvas lo = concreteBase(64, 40, {98, 102, 102, 255}, 101), hi = concreteBase(64, 64, {112, 116, 116, 255}, 102);
    lo.rect(0, 0, 64, 5, {168, 134, 38, 255}).rect(0, 5, 64, 1, grey(40)).rect(0, 36, 64, 4, grey(46));
    lo.stains({70, 62, 50, 255}, 0.55f, 0.6f, 6, 110);
    hi.rect(0, 0, 64, 1, grey(60)).rect(0, 1, 64, 1, grey(140)).rect(31, 0, 1, 64, grey(70)).rect(32, 0, 1, 64, grey(136));
    for (int x : {8, 24, 40, 56})
      for (int y : {12, 50}) hi.rect(x, y, 2, 2, grey(52));
    hi.streaks({58, 50, 42, 255}, 26, 26, 0.55f, 104);
    concrete = make(lo, hi);
  }
  {
    Canvas lo = wornMetal(64, 40, {74, 88, 92, 255}, 121, 0.35f), hi = wornMetal(64, 64, {104, 120, 120, 255}, 122, 0.2f);
    lo.frame(0, 2, 32, 34, {118, 132, 134, 255}, {36, 44, 48, 255}).frame(32, 2, 32, 34, {118, 132, 134, 255}, {36, 44, 48, 255});
    lo.rect(0, 0, 64, 2, {150, 90, 36, 255}).rect(0, 36, 64, 4, {30, 34, 38, 255});
    rivets(lo, 3, 5, 60, 30, 26, {140, 150, 150, 255}, {40, 46, 50, 255});
    hi.frame(0, 0, 64, 32, {140, 154, 154, 255}, {48, 58, 60, 255}).frame(0, 32, 64, 32, {140, 154, 154, 255}, {48, 58, 60, 255});
    hi.streaks({60, 58, 48, 255}, 20, 22, 0.5f, 124);
    panel = make(lo, hi);
  }
  {
    Canvas lo = wornMetal(64, 40, {70, 76, 74, 255}, 131, 0.5f), hi(64, 64, {92, 102, 100, 255});
    lo.rect(0, 36, 64, 4, {28, 30, 32, 255});
    Canvas hz = hazardStripes(64, 8, 8);
    lo.blit(hz, 0, 0).rect(0, 8, 64, 1, grey(24));
    lo.frame(4, 12, 24, 20, {40, 44, 44, 255}, {110, 116, 112, 255}).frame(36, 12, 24, 20, {40, 44, 44, 255}, {110, 116, 112, 255});
    hi.shade([&](int x, int y, Color o) {  // corrugated sheet
      float s = std::sin(x / 64.0f * kTau * 8);
      return mulColor(o, 0.82f + 0.26f * s + 0.16f * (tileFbm(x / 64.0f, y / 64.0f, 4, 3, 132) - 0.5f));
    });
    hi.rect(0, 0, 64, 3, {64, 70, 70, 255}).rect(0, 3, 64, 1, {136, 144, 140, 255});
    hi.stains({104, 58, 30, 255}, 0.58f, 0.8f, 4, 133).streaks({88, 50, 28, 255}, 22, 30, 0.6f, 134).noise(0.05f, 135);
    industrial = make(lo, hi);
  }
  {
    Canvas lo = wornMetal(64, 40, {58, 76, 86, 255}, 141, 0.05f), hi = wornMetal(64, 64, {128, 142, 144, 255}, 142, 0.04f);
    lo.rect(0, 0, 64, 1, {170, 184, 184, 255}).rect(0, 3, 64, 2, {184, 60, 44, 255}).rect(0, 36, 64, 4, {24, 30, 34, 255});
    lo.rect(0, 8, 1, 28, {30, 40, 46, 255}).rect(1, 8, 1, 28, {96, 114, 122, 255});
    hi.frame(0, 0, 64, 64, {168, 180, 180, 255}, {70, 82, 86, 255}).rect(32, 0, 1, 64, {76, 88, 92, 255}).rect(33, 0, 1, 64, {164, 176, 176, 255});
    hi.frame(40, 20, 16, 9, {66, 78, 82, 255}, {170, 182, 182, 255});
    for (int i = 0; i < 3; i++) hi.rect(42, 22 + i * 2, 12, 1, {50, 60, 64, 255});
    clean = make(lo, hi);
  }
  {
    auto bricks = [](int h, Color base, uint32_t seed) {
      Canvas c(64, h, {60, 54, 50, 255});
      for (int y = 0; y < h / 8; y++)
        for (int x = 0; x < 4; x++) {
          int px = x * 16 + (y & 1) * 8;
          Color b = mulColor(base, 0.72f + 0.5f * hash2(x, y, seed));
          c.rect(px, y * 8, 15, 7, b).rect(px, y * 8, 15, 1, mulColor(b, 1.3f)).rect(px, y * 8 + 6, 15, 1, mulColor(b, 0.66f));
        }
      c.noise(0.10f, seed + 1);
      return c;
    };
    Canvas lo = bricks(40, {92, 62, 48, 255}, 151), hi = bricks(64, {120, 82, 62, 255}, 152);
    lo.rect(0, 0, 64, 3, {112, 112, 104, 255}).rect(0, 3, 64, 1, grey(36)).rect(0, 36, 64, 4, grey(34));
    hi.stains({44, 38, 36, 255}, 0.55f, 0.75f, 3, 154).streaks({46, 40, 36, 255}, 18, 24, 0.5f, 155);
    brick = make(lo, hi);
  }

  // ------------------------------------------------------------------- props
  {
    Canvas c(64, 64, grey(150));  // neutral corrugated sheet, tinted per container
    c.shade([&](int x, int y, Color o) {
      int p = x % 8;
      float s = p < 3 ? 1.12f : p == 3 ? 0.72f : p < 7 ? 0.88f : 1.22f;
      return mulColor(o, s * (0.84f + 0.3f * tileFbm(x / 64.0f, y / 64.0f, 4, 4, 201)));
    });
    c.rect(0, 0, 64, 4, grey(108)).rect(0, 4, 64, 1, grey(50)).rect(0, 59, 64, 5, grey(90)).rect(0, 58, 64, 1, grey(180));
    c.stains({98, 62, 40, 255}, 0.58f, 0.85f, 4, 203).streaks({100, 62, 38, 255}, 22, 22, 0.6f, 204).noise(0.05f, 205);
    container = c.quantize(24).upload();
  }
  {
    Canvas c(64, 64, {126, 98, 60, 255});
    for (int y = 0; y < 64; y += 10) {
      float v = 0.8f + 0.35f * hash2(3, y, 210);
      for (int j = 0; j < 9; j++)
        for (int x = 0; x < 64; x++) c.at(x, y + j) = mulColor({126, 98, 60, 255}, v * (0.82f + 0.36f * tileNoise(x / 64.0f, (y + j) / 64.0f, 4 + (x & 1), 211 + y)));
      c.rect(0, y + 9, 64, 1, {40, 28, 18, 255});
    }
    auto beam = [&](int x, int y, int w, int h) {
      c.rect(x, y, w, h, {150, 120, 76, 255}).frame(x, y, w, h, {186, 154, 104, 255}, {64, 46, 28, 255});
    };
    for (int i = 0; i < 64; i++) c.rect(i, 60 - i, 1, 8, {146, 116, 72, 255}).rect(i, 60 - i, 1, 1, {180, 148, 98, 255}).rect(i, 67 - i, 1, 1, {58, 42, 26, 255});
    beam(0, 0, 64, 9);
    beam(0, 55, 64, 9);
    beam(0, 0, 9, 64);
    beam(55, 0, 9, 64);
    for (int x : {3, 58})
      for (int y : {3, 58}) c.rect(x, y, 2, 2, {40, 36, 34, 255});
    c.noise(0.07f, 214).stains({50, 38, 26, 255}, 0.6f, 0.6f, 4, 215);
    c.text("B-7", 24, 27, {44, 30, 18, 255});
    crate = c.quantize(20).upload();
  }
  {
    Canvas c(64, 64, grey(150));
    c.shade([&](int x, int y, Color o) { return mulColor(o, 0.8f + 0.4f * tileFbm(x / 64.0f, y / 64.0f, 4, 3, 221)); });
    for (int y : {0, 20, 42, 61}) c.rect(0, y, 64, 1, grey(212)).rect(0, y + 1, 64, 2, grey(84));
    c.rect(0, 25, 64, 12, {188, 160, 60, 255});
    c.text("DANGER", 2, 28, {28, 26, 24, 255}).text("DANGER", 34, 28, {28, 26, 24, 255});
    c.stains({96, 54, 32, 255}, 0.58f, 0.9f, 5, 223).noise(0.06f, 224);
    barrel = c.quantize(20).upload();
  }
  metal = [] {
    Canvas c = wornMetal(64, 64, {118, 124, 126, 255}, 231, 0.25f);
    c.frame(0, 0, 64, 64, {170, 174, 172, 255}, {52, 56, 60, 255});
    rivets(c, 4, 4, 58, 58, 53, {186, 188, 184, 255}, {52, 54, 58, 255});
    return c.quantize(18).upload();
  }();
  pipe = [] {
    Canvas c(32, 64, grey(150));
    c.shade([&](int x, int y, Color o) { return mulColor(o, 0.84f + 0.3f * tileFbm(x / 32.0f, y / 64.0f, 4, 3, 241)); });
    c.rect(0, 0, 32, 5, grey(176)).rect(0, 5, 32, 1, grey(60)).rect(0, 63, 32, 1, grey(60)).stains({92, 56, 36, 255}, 0.6f, 0.8f, 4, 242);
    return c.quantize(16).upload();
  }();
  machine = [] {
    Canvas c = wornMetal(64, 64, {92, 110, 98, 255}, 251, 0.4f);
    c.frame(0, 0, 64, 64, {140, 156, 142, 255}, {36, 44, 40, 255}).frame(5, 8, 54, 30, {48, 58, 52, 255}, {136, 150, 138, 255});
    for (int i = 0; i < 6; i++) c.rect(9, 12 + i * 4, 46, 2, {36, 42, 40, 255});
    Canvas hz = hazardStripes(64, 10, 6);
    c.blit(hz, 0, 50).rect(8, 42, 5, 5, {190, 44, 34, 255}).rect(16, 42, 5, 5, {60, 170, 70, 255}).rect(24, 42, 5, 5, {196, 170, 60, 255});
    c.rect(36, 41, 22, 7, {196, 196, 180, 255}).text("P-40", 38, 41, {30, 30, 30, 255});
    return c.quantize(24).upload();
  }();
  console = [] {
    Canvas c = wornMetal(64, 64, {74, 88, 96, 255}, 261, 0.05f);
    c.frame(0, 0, 64, 64, {120, 136, 144, 255}, {30, 36, 42, 255});
    for (int y = 0; y < 4; y++)
      for (int x = 0; x < 9; x++) {
        float h = hash2(x, y, 262);
        Color k = h > 0.85f ? Color{210, 60, 44, 255} : h > 0.7f ? Color{80, 190, 96, 255} : h > 0.6f ? Color{214, 180, 70, 255} : Color{150, 160, 160, 255};
        c.rect(5 + x * 6, 36 + y * 6, 4, 3, k).rect(5 + x * 6, 39 + y * 6, 4, 1, {24, 28, 32, 255});
      }
    c.rect(4, 4, 56, 26, {18, 34, 34, 255}).frame(4, 4, 56, 26, {26, 32, 36, 255}, {132, 146, 150, 255});
    for (int i = 0; i < 5; i++) c.rect(8, 8 + i * 4, 10 + (int)(36 * hash2(i, 1, 263)), 1, {80, 220, 140, 255});
    return c.quantize(28).upload();
  }();
  screen = [] {
    Canvas c(64, 48, {8, 30, 26, 255});
    for (int i = 0; i < 64; i += 8) c.rect(i, 0, 1, 48, {14, 54, 44, 255});
    for (int i = 0; i < 48; i += 8) c.rect(0, i, 64, 1, {14, 54, 44, 255});
    for (int x = 0; x < 63; x++) {
      auto f = [](int q) { return (int)(24 - 10 * std::sin(q * 0.23f) - 6 * std::sin(q * 0.61f)); };
      c.line(x, f(x), x + 1, f(x + 1), {110, 255, 170, 255});
    }
    for (int i = 0; i < 6; i++) c.rect(3, 34 + i * 2, 6 + (int)(24 * hash2(i, 2, 5)), 1, {60, 180, 130, 255});
    return c.upload(false);
  }();
  monitors = [] {
    Canvas c(128, 48, {30, 36, 40, 255});
    c.noise(0.12f, 271);
    for (int y = 0; y < 2; y++)
      for (int x = 0; x < 5; x++) {
        int px = 2 + x * 25, py = 2 + y * 23;
        c.rect(px, py, 23, 20, {16, 20, 22, 255});
        float h = hash2(x, y, 272);
        Color b = h > 0.7f ? Color{60, 92, 120, 255} : h > 0.25f ? Color{56, 104, 82, 255} : Color{24, 30, 32, 255};
        for (int j = 0; j < 16; j++)
          for (int i = 0; i < 19; i++) {
            float n = tileNoise(i / 19.0f, j / 16.0f, 4, 273 + x + y * 7);
            c.at(px + 2 + i, py + 2 + j) = mulColor(b, (0.6f + n) * (j & 1 ? 0.8f : 1.1f));
          }
        c.rect(px + 2, py + 12, 19, 1, mulColor(b, 0.4f));
      }
    return c.upload(false);
  }();
  rack = [] {
    Canvas c(32, 64, {46, 52, 58, 255});
    c.noise(0.1f, 281).frame(0, 0, 32, 64, {92, 100, 106, 255}, {20, 24, 28, 255});
    for (int y = 4; y < 60; y += 7) {
      c.rect(3, y, 26, 5, {28, 32, 36, 255}).rect(3, y, 26, 1, {70, 78, 84, 255});
      for (int x = 0; x < 6; x++) {
        float h = hash2(x, y, 282);
        if (h > 0.45f) c.rect(5 + x * 4, y + 2, 2, 1, h > 0.9f ? Color{255, 90, 60, 255} : h > 0.7f ? Color{255, 210, 90, 255} : Color{90, 240, 130, 255});
      }
    }
    return c.upload();
  }();
  locker = [] {
    Canvas c = wornMetal(32, 64, {86, 104, 112, 255}, 291, 0.2f);
    c.frame(0, 0, 32, 64, {134, 150, 156, 255}, {34, 42, 48, 255}).rect(15, 0, 1, 64, {34, 42, 48, 255});
    for (int i = 0; i < 4; i++) c.rect(4, 7 + i * 3, 8, 1, {34, 42, 48, 255}).rect(19, 7 + i * 3, 8, 1, {34, 42, 48, 255});
    c.rect(12, 32, 2, 6, {190, 190, 180, 255}).rect(28, 32, 2, 6, {190, 190, 180, 255});
    return c.quantize(16).upload();
  }();
  desk = [] {
    Canvas c = wornMetal(64, 64, {104, 96, 82, 255}, 301, 0.0f);
    c.frame(0, 0, 64, 64, {150, 140, 120, 255}, {44, 40, 34, 255});
    c.rect(8, 10, 18, 24, {206, 204, 190, 255});
    for (int i = 0; i < 8; i++) c.rect(10, 13 + i * 2, 6 + (int)(8 * hash2(i, 3, 302)), 1, {80, 80, 86, 255});
    c.rect(34, 8, 22, 14, {36, 40, 44, 255}).rect(36, 26, 18, 7, {60, 64, 68, 255}).rect(12, 42, 14, 10, {60, 84, 120, 255}).rect(46, 42, 6, 6, {170, 60, 44, 255});
    return c.quantize(20).upload();
  }();
  belt = [] {
    Canvas c(32, 32, {44, 44, 46, 255});
    c.noise(0.18f, 311);
    for (int x = 0; x < 32; x += 8) c.rect(x, 0, 2, 32, {74, 74, 76, 255}).rect(x + 2, 0, 1, 32, {20, 20, 22, 255});
    c.rect(0, 0, 32, 3, {172, 140, 40, 255}).rect(0, 29, 32, 3, {172, 140, 40, 255});
    return c.quantize(12).upload();
  }();
  door = [] {
    Canvas c = wornMetal(32, 64, {122, 134, 138, 255}, 321, 0.12f);
    c.frame(0, 0, 32, 64, {176, 186, 186, 255}, {42, 50, 54, 255}).frame(4, 6, 24, 20, {60, 70, 74, 255}, {160, 170, 170, 255});
    c.rect(7, 10, 18, 9, {28, 44, 54, 255}).rect(8, 11, 7, 2, {86, 130, 146, 255});
    Canvas hz = hazardStripes(32, 7, 6);
    c.blit(hz, 0, 54).rect(0, 34, 32, 2, {58, 66, 70, 255}).rect(4, 40, 24, 9, {100, 110, 114, 255});
    return c.quantize(20).upload(false);
  }();
  vault = [] {
    Canvas c = wornMetal(32, 64, {128, 62, 50, 255}, 331, 0.15f);
    c.frame(0, 0, 32, 64, {188, 110, 90, 255}, {44, 22, 20, 255}).frame(3, 4, 26, 24, {70, 32, 28, 255}, {176, 96, 80, 255}).frame(3, 32, 26, 20, {70, 32, 28, 255}, {176, 96, 80, 255});
    rivets(c, 5, 6, 24, 22, 20, {206, 150, 130, 255}, {60, 30, 26, 255});
    Canvas hz = hazardStripes(32, 8, 6);
    c.blit(hz, 0, 54).text("1", 14, 36, {236, 226, 200, 255}, 2);
    return c.quantize(20).upload(false);
  }();
  goods = [] {
    Canvas c(64, 64, {22, 24, 26, 255});
    for (int s = 0; s < 3; s++) {
      int y = s * 21;
      int x = 1;
      int i = 0;
      while (x < 60) {
        int w = 7 + (int)(12 * hash2(i, s, 341)), h = 9 + (int)(8 * hash2(i, s, 342));
        w = std::min(w, 63 - x);
        float t = hash2(i, s, 343);
        Color b = t > 0.7f ? Color{96, 110, 92, 255} : t > 0.35f ? Color{142, 110, 70, 255} : Color{92, 100, 116, 255};
        c.rect(x, y + 18 - h, w, h, b).frame(x, y + 18 - h, w, h, mulColor(b, 1.4f), mulColor(b, 0.5f)).rect(x + 2, y + 18 - h / 2, w / 2, 2, {206, 200, 180, 255});
        x += w + 1;
        i++;
      }
      c.rect(0, y + 18, 64, 2, {124, 84, 44, 255}).rect(0, y + 20, 64, 1, {46, 30, 18, 255});
    }
    c.noise(0.06f, 345);
    return c.quantize(24).upload();
  }();
  vending = [] {
    Canvas c(32, 64, {146, 36, 34, 255});
    c.noise(0.06f, 351).frame(0, 0, 32, 64, {210, 90, 80, 255}, {56, 14, 14, 255}).rect(3, 4, 26, 9, {230, 224, 206, 255}).text("COLA", 7, 5, {146, 36, 34, 255});
    c.rect(3, 16, 18, 32, {22, 30, 38, 255});
    for (int y = 0; y < 4; y++)
      for (int x = 0; x < 4; x++) c.rect(5 + x * 4, 18 + y * 7, 3, 5, hash2(x, y, 352) > 0.5f ? Color{214, 60, 50, 255} : Color{80, 160, 210, 255});
    c.rect(24, 20, 5, 9, {190, 190, 180, 255}).rect(4, 52, 16, 6, {18, 18, 20, 255});
    return c.upload(false);
  }();
  lamp = [] {
    Canvas c(16, 16, {250, 250, 236, 255});
    c.frame(0, 0, 16, 16, {170, 176, 170, 255}, {110, 116, 112, 255}).rect(7, 1, 1, 14, {190, 196, 190, 255});
    return c.upload();
  }();
  wood = [] {
    Canvas c(32, 32, BLANK);
    for (int y = 0; y < 32; y += 8) c.rect(0, y, 32, 6, mulColor({146, 116, 74, 255}, 0.8f + 0.4f * hash2(y, 1, 361))).rect(0, y + 5, 32, 1, {70, 50, 30, 255});
    c.noise(0.12f, 362);
    return c.upload();
  }();
  yellow = [] {
    Canvas c = wornMetal(32, 32, {196, 150, 36, 255}, 371, 0.3f);
    c.frame(0, 0, 32, 32, {236, 200, 90, 255}, {80, 58, 16, 255});
    return c.quantize(12).upload();
  }();
  gate = [] {
    Canvas c(64, 64, {104, 112, 114, 255});
    for (int y = 0; y < 64; y += 6) c.rect(0, y, 64, 1, {160, 166, 166, 255}).rect(0, y + 4, 64, 2, {54, 60, 62, 255});
    c.stains({96, 58, 36, 255}, 0.58f, 0.8f, 4, 381).noise(0.06f, 382);
    return c.quantize(16).upload();
  }();
  cardboard = [] {
    Canvas c(64, 64, {158, 124, 78, 255});
    c.shade([&](int x, int y, Color o) { return mulColor(o, 0.9f + 0.2f * tileFbm(x / 64.0f, y / 64.0f, 4, 3, 391) - ((y % 3) ? 0.0f : 0.05f)); });
    c.frame(0, 0, 64, 64, {186, 152, 102, 255}, {90, 66, 38, 255}).rect(0, 29, 64, 6, {190, 168, 120, 255}).rect(0, 29, 64, 1, {130, 104, 66, 255});
    c.text("FRAGILE", 15, 12, {110, 38, 28, 255}).frame(24, 42, 16, 14, {90, 60, 36, 255}, {90, 60, 36, 255}).text("B1", 28, 45, {90, 60, 36, 255});
    return c.quantize(16).upload();
  }();
  tank = [] {
    Canvas c = wornMetal(64, 64, {132, 140, 136, 255}, 401, 0.45f);
    for (int y : {0, 21, 42}) c.rect(0, y, 64, 2, {176, 182, 176, 255}).rect(0, y + 2, 64, 1, {56, 60, 60, 255});
    for (int x = 2; x < 64; x += 8)
      for (int y : {5, 18, 26, 39, 47, 60}) c.rect(x, y, 1, 1, {60, 62, 62, 255});
    c.streaks({96, 54, 30, 255}, 26, 24, 0.7f, 402);
    return c.quantize(20).upload();
  }();
  gauge = [] {
    Canvas c(32, 32, {60, 64, 66, 255});
    c.disc(15.5f, 15.5f, 14, {36, 38, 40, 255}).disc(15.5f, 15.5f, 12, {218, 212, 190, 255});
    for (int i = -4; i <= 4; i++) c.disc(15.5f + 9.5f * std::sin(i * 0.5f), 15.5f - 9.5f * std::cos(i * 0.5f), 0.8f, i > 2 ? Color{190, 40, 30, 255} : Color{30, 30, 30, 255});
    c.line(15, 15, 21, 8, {190, 40, 30, 255});
    return c.upload(false);
  }();

  // ----------------------------------------------------------------- effects
  glow = radial(32, [](float d) { return Color{255, 255, 255, (unsigned char)(255 * std::pow(saturate(1 - d), 1.8f))}; });
  blob = radial(32, [](float d) { return Color{0, 0, 0, (unsigned char)(190 * smooth(1.0f, 0.35f, d))}; });
  {
    Canvas c(32, 32, BLANK);
    c.shade([](int x, int y, Color) {
      float d = std::sqrt((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)) / 15.5f;
      float n = tileFbm(x / 32.0f, y / 32.0f, 4, 3, 411);
      return Color{220, 226, 228, (unsigned char)(255 * saturate((1 - d) * 1.4f) * saturate(n * 1.9f - 0.45f))};
    });
    smoke = c.upload(false);
  }
  {
    Canvas c(32, 32, BLANK);
    c.shade([](int x, int y, Color) {
      float dx = x - 15.5f, dy = y - 15.5f, d = std::sqrt(dx * dx + dy * dy) / 15.5f, a = std::atan2(dy, dx);
      float spike = 0.45f + 0.5f * std::pow(std::fabs(std::cos(a * 2.5f)), 5.0f);
      float v = saturate((spike - d) * 3.0f);
      return Color{255, (unsigned char)(210 + 45 * saturate(1 - d * 2)), (unsigned char)(110 + 145 * saturate(1 - d * 2.5f)), (unsigned char)(255 * v)};
    });
    flash = c.upload(false);
  }
  {
    Canvas c(4, 4, WHITE);
    spark = c.upload(false);
  }
  {
    Canvas c(64, 64, BLACK);
    c.shade([](int x, int y, Color) { int v = (int)(255 * std::pow(hash2(x, y, 421), 1.6f)); return grey(v); });
    noise = c.upload();
  }
}

Canvas Assets::sign(const std::string& text, Color bg, Color fg) {
  int w = std::max(24, textWidth(text) + 8);
  Canvas c(w, 15, bg);
  c.frame(0, 0, w, 15, mulColor(bg, 1.4f), mulColor(bg, 0.5f)).frame(1, 1, w - 2, 13, fg, fg).text(text, 4, 4, fg);
  c.shade([&](int x, int y, Color o) { return hash2(x, y, 501) > 0.94f ? mulColor(o, 0.55f) : mulColor(o, 0.9f + 0.2f * hash2(x, y, 502)); });
  return c;
}

WallStyle Assets::wall(const std::string& n) const {
  if (n == "panel") return panel;
  if (n == "industrial") return industrial;
  if (n == "clean") return clean;
  if (n == "brick") return brick;
  return concrete;
}

Texture2D Assets::floor(const std::string& n) const {
  if (n == "plate") return plate;
  if (n == "tile") return tile;
  if (n == "grate") return grate;
  if (n == "hazard") return hazard;
  if (n == "mark") return mark;
  return slab;
}

void Assets::unload() {
  for (Texture2D t : {slab, plate, tile, grate, hazard, mark, ceiling, duct, cap, concrete.low, concrete.high, panel.low, panel.high,
                      industrial.low, industrial.high, clean.low, clean.high, brick.low, brick.high, container, crate, barrel, metal,
                      pipe, machine, console, screen, monitors, rack, locker, desk, belt, door, vault, goods, vending, lamp, wood,
                      yellow, gate, cardboard, tank, gauge, glow, smoke, flash, blob, spark, noise})
    UnloadTexture(t);
}
