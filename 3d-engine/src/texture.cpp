#include "engine/engine.hpp"

namespace eng {

static unsigned rngNext(unsigned& s) {
  s = s * 1664525u + 1013904223u;
  return s;
}
static float rngf(unsigned& s) { return (rngNext(s) >> 8) / 16777215.0f; }
static unsigned char clampb(int v) { return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

Texture2D texFromImage(Image img, bool repeat) {
  Texture2D tex = LoadTextureFromImage(img);
  SetTextureFilter(tex, TEXTURE_FILTER_POINT);
  SetTextureWrap(tex, repeat ? TEXTURE_WRAP_REPEAT : TEXTURE_WRAP_CLAMP);
  UnloadImage(img);
  return tex;
}

Texture2D makeWhiteTex() {
  Image img = GenImageColor(2, 2, WHITE);
  return texFromImage(img, true);
}

Texture2D makeNoiseTex(int size, Color base, float variance, unsigned seed) {
  Image img = GenImageColor(size, size, base);
  unsigned s = seed ? seed : 1;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = (rngf(s) - 0.5f) * variance;
      Color c{clampb((int)(base.r + n * 255)), clampb((int)(base.g + n * 255)), clampb((int)(base.b + n * 255)), 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  return texFromImage(img, true);
}

Texture2D makeConcreteTex(int size, unsigned seed) {
  Image img = GenImageColor(size, size, Color{92, 94, 90, 255});
  unsigned s = seed ? seed : 3;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = rngf(s);
      int v = 96 + (int)(n * 30);
      if (((x / 8) + (y / 8)) % 2 == 0) v -= 6;
      if (n > 0.92f) v -= 18;
      Color c{clampb(v), clampb(v + 1), clampb(v - 2), 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  return texFromImage(img, true);
}

Texture2D makeRustMetalTex(int size, unsigned seed) {
  Image img = GenImageColor(size, size, Color{78, 72, 64, 255});
  unsigned s = seed ? seed : 9;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = rngf(s);
      int r = 70 + (int)(n * 20);
      int g = 68 + (int)(n * 16);
      int b = 62 + (int)(n * 12);
      if (n > 0.78f) {
        r = 118 + (int)(rngf(s) * 40);
        g = 58 + (int)(rngf(s) * 20);
        b = 28;
      }
      if ((x % 16) == 0 || (y % 16) == 0) {
        r -= 12;
        g -= 12;
        b -= 10;
      }
      ImageDrawPixel(&img, x, y, Color{clampb(r), clampb(g), clampb(b), 255});
    }
  }
  return texFromImage(img, true);
}

Texture2D makeCrateTex(int size, unsigned seed) {
  Image img = GenImageColor(size, size, Color{122, 84, 42, 255});
  unsigned s = seed ? seed : 11;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      int plank = y / (size / 4);
      float n = rngf(s);
      int r = 110 + plank * 6 + (int)(n * 18);
      int g = 74 + plank * 4 + (int)(n * 12);
      int b = 36 + (int)(n * 8);
      if (y % (size / 4) == 0 || x == 0 || x == size - 1) {
        r -= 30;
        g -= 22;
        b -= 12;
      }
      ImageDrawPixel(&img, x, y, Color{clampb(r), clampb(g), clampb(b), 255});
    }
  }
  return texFromImage(img, true);
}

Texture2D makeHazardTex(int size) {
  Image img = GenImageColor(size, size, Color{30, 30, 28, 255});
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      int stripe = ((x + y) / 6) % 2;
      Color c = stripe ? Color{214, 176, 36, 255} : Color{28, 28, 26, 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  return texFromImage(img, true);
}

Texture2D makeFloorTex(int size, unsigned seed) {
  Image img = GenImageColor(size, size, Color{78, 80, 74, 255});
  unsigned s = seed ? seed : 5;
  int tile = size / 4;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = rngf(s);
      int v = 70 + (int)(n * 18);
      if (x % tile == 0 || y % tile == 0) v -= 16;
      ImageDrawPixel(&img, x, y, Color{clampb(v), clampb(v + 2), clampb(v - 3), 255});
    }
  }
  return texFromImage(img, true);
}

Texture2D makeGrateTex(int size) {
  Image img = GenImageColor(size, size, Color{46, 50, 52, 255});
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      bool hole = (x % 8) >= 2 && (x % 8) <= 5 && (y % 8) >= 2 && (y % 8) <= 5;
      Color c = hole ? Color{18, 20, 22, 255} : Color{70, 74, 76, 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  return texFromImage(img, true);
}

Texture2D makeCamoTex(int size, Color a, Color b, unsigned seed) {
  Image img = GenImageColor(size, size, a);
  unsigned s = seed ? seed : 21;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = rngf(s);
      Color c = n > 0.55f ? b : a;
      if (n > 0.85f) c = Color{(unsigned char)((a.r + b.r) / 2), (unsigned char)((a.g + b.g) / 2),
                               (unsigned char)((a.b + b.b) / 2), 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  return texFromImage(img, true);
}

}  // namespace eng
