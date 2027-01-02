// Procedural textures: a small CPU canvas with noise, drawing helpers and palette
// reduction (PSX textures were mostly 16 or 256 colours through a CLUT).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "eng/math.hpp"

namespace eng {

class Canvas {
 public:
  Canvas(int w, int h, Color fill = BLACK) : w_(w), h_(h), px_(w * h, fill) {}
  int w() const { return w_; }
  int h() const { return h_; }
  // Coordinates wrap around, which keeps every pattern tileable.
  Color& at(int x, int y) { return px_[((y % h_ + h_) % h_) * w_ + ((x % w_ + w_) % w_)]; }
  Color get(int x, int y) const { return const_cast<Canvas*>(this)->at(x, y); }

  Canvas& shade(const std::function<Color(int, int, Color)>& fn);
  Canvas& rect(int x, int y, int w, int h, Color c);
  Canvas& frame(int x, int y, int w, int h, Color light, Color dark);
  Canvas& line(int x0, int y0, int x1, int y1, Color c);
  Canvas& disc(float cx, float cy, float r, Color c);
  Canvas& noise(float amount, uint32_t seed);                                   // per-pixel grain
  Canvas& stains(Color c, float threshold, float strength, int period, uint32_t seed);  // large blotches
  Canvas& streaks(Color c, int count, int maxLen, float strength, uint32_t seed);       // vertical drips
  Canvas& text(const std::string& s, int x, int y, Color c, int scale = 1);
  Canvas& blit(const Canvas& src, int x, int y);
  Canvas& quantize(int colors);

  Texture2D upload(bool repeat = true) const;
  Image image() const;  // caller unloads

 private:
  int w_, h_;
  std::vector<Color> px_;
};

// Tileable value noise, result in 0..1. `period` is the number of lattice cells across the texture.
float tileNoise(float u, float v, int period, uint32_t seed);
float tileFbm(float u, float v, int period, int octaves, uint32_t seed);
float hash2(int x, int y, uint32_t seed);

}  // namespace eng
