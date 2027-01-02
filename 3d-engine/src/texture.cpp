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
      int v = 78 + (int)(n * 22);
      if (((x / 8) + (y / 8)) % 2 == 0) v -= 5;
      if (n > 0.92f) v -= 14;
      Color c{clampb(v - 6), clampb(v + 2), clampb(v + 6), 255};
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
      int r = 58 + (int)(n * 16);
      int g = 68 + (int)(n * 16);
      int b = 74 + (int)(n * 14);
      if (n > 0.86f) {
        r = 92;
        g = 78;
        b = 58;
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
  Image img = GenImageColor(size, size, Color{78, 86, 74, 255});
  unsigned s = seed ? seed : 11;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      float n = rngf(s);
      int r = 62 + (int)(n * 14);
      int g = 72 + (int)(n * 14);
      int b = 60 + (int)(n * 10);
      if (x < 3 || y < 3 || x > size - 4 || y > size - 4) {
        r -= 16;
        g -= 16;
        b -= 14;
      }
      // Stencil block, original marking rather than a copied logo.
      if (x > size / 4 && x < size * 3 / 4 && y > size / 3 && y < size / 2) {
        r = 168;
        g = 164;
        b = 120;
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
      int v = 52 + (int)(n * 14);
      if (x % tile == 0 || y % tile == 0) v -= 12;
      ImageDrawPixel(&img, x, y, Color{clampb(v - 4), clampb(v + 2), clampb(v + 4), 255});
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
