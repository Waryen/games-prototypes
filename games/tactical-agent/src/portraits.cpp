#include "engine/engine.hpp"

Texture2D makePortrait(bool agent) {
  const int S = 64;
  Image img = GenImageColor(S, S, Color{8, 18, 14, 255});
  Color skin = agent ? Color{196, 154, 118, 255} : Color{168, 132, 104, 255};
  Color hair = agent ? Color{42, 36, 32, 255} : Color{28, 28, 30, 255};
  Color suit = agent ? Color{36, 62, 96, 255} : Color{48, 56, 44, 255};
  Color eye = Color{20, 22, 18, 255};
  // Backdrop scanlines
  for (int y = 0; y < S; y++) {
    for (int x = 0; x < S; x++) {
      if ((y & 1) == 0) ImageDrawPixel(&img, x, y, Color{10, 24, 18, 255});
    }
  }
  auto fill = [&](int x0, int y0, int x1, int y1, Color c) {
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++)
        if (x >= 0 && y >= 0 && x < S && y < S) ImageDrawPixel(&img, x, y, c);
  };
  fill(18, 40, 46, 64, suit);
  fill(22, 16, 42, 42, skin);
  fill(20, 12, 44, 22, hair);
  fill(18, 18, 22, 34, hair);
  fill(42, 18, 46, 34, hair);
  fill(26, 26, 30, 29, eye);
  fill(34, 26, 38, 29, eye);
  fill(30, 32, 34, 34, Color{150, 100, 80, 255});
  fill(27, 36, 37, 38, Color{120, 70, 60, 255});
  if (!agent) {
    fill(24, 24, 40, 26, Color{30, 30, 28, 255});  // glasses
  } else {
    fill(20, 14, 44, 18, Color{24, 40, 70, 255});  // bandana hint
  }
  Texture2D tex = LoadTextureFromImage(img);
  SetTextureFilter(tex, TEXTURE_FILTER_POINT);
  UnloadImage(img);
  return tex;
}
