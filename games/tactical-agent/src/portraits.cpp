#include "engine/engine.hpp"

Texture2D makePortrait(bool agent) {
  const int S = 96;
  Image img = GenImageColor(S, S, Color{6, 22, 16, 255});
  Color skin = agent ? Color{92, 168, 112, 255} : Color{78, 150, 104, 255};
  Color hair = agent ? Color{28, 70, 48, 255} : Color{20, 52, 40, 255};
  Color suit = agent ? Color{24, 78, 62, 255} : Color{30, 64, 52, 255};
  Color hi = Color{150, 220, 160, 255};
  for (int y = 0; y < S; y++) {
    for (int x = 0; x < S; x++) {
      int v = ((x * 13 + y * 7) & 7);
      Color c = (y & 1) ? Color{8, 28, 20, 255} : Color{10, 34, 24, 255};
      if (v == 0) c = Color{12, 40, 28, 255};
      ImageDrawPixel(&img, x, y, c);
    }
  }
  auto fill = [&](int x0, int y0, int x1, int y1, Color c) {
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++)
        if (x >= 0 && y >= 0 && x < S && y < S) ImageDrawPixel(&img, x, y, c);
  };
  fill(28, 62, 68, 96, suit);
  fill(34, 28, 62, 66, skin);
  fill(32, 18, 64, 34, hair);
  fill(30, 28, 36, 52, hair);
  fill(60, 28, 66, 52, hair);
  fill(40, 40, 46, 46, Color{12, 28, 20, 255});
  fill(52, 40, 58, 46, Color{12, 28, 20, 255});
  fill(42, 41, 44, 43, hi);
  fill(54, 41, 56, 43, hi);
  fill(46, 48, 52, 54, Color{60, 120, 84, 255});
  fill(42, 56, 56, 59, Color{40, 90, 64, 255});
  if (!agent) {
    fill(36, 38, 62, 42, Color{16, 40, 30, 255});
    fill(38, 22, 58, 28, Color{18, 48, 36, 255});
  } else {
    fill(30, 20, 66, 28, Color{20, 70, 52, 255});
    fill(62, 26, 78, 34, Color{20, 70, 52, 255});
    fill(70, 32, 84, 40, Color{18, 60, 46, 255});
  }
  Texture2D tex = LoadTextureFromImage(img);
  SetTextureFilter(tex, TEXTURE_FILTER_POINT);
  UnloadImage(img);
  return tex;
}
