#include "eng/texture.hpp"

#include <algorithm>
#include <map>

#include "eng/text.hpp"

namespace eng {

float hash2(int x, int y, uint32_t seed) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0f;
}

float tileNoise(float u, float v, int period, uint32_t seed) {
  float x = u * period, y = v * period;
  int xi = (int)std::floor(x), yi = (int)std::floor(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  auto h = [&](int a, int b) { return hash2(((a % period) + period) % period, ((b % period) + period) % period, seed); };
  return mixf(mixf(h(xi, yi), h(xi + 1, yi), fx), mixf(h(xi, yi + 1), h(xi + 1, yi + 1), fx), fy);
}

float tileFbm(float u, float v, int period, int octaves, uint32_t seed) {
  float s = 0, a = 0.5f, n = 0;
  for (int i = 0; i < octaves; i++) {
    s += a * tileNoise(u, v, period, seed + i * 17u);
    n += a;
    a *= 0.5f;
    period *= 2;
  }
  return s / n;
}

Canvas& Canvas::shade(const std::function<Color(int, int, Color)>& fn) {
  for (int y = 0; y < h_; y++)
    for (int x = 0; x < w_; x++) at(x, y) = fn(x, y, at(x, y));
  return *this;
}
Canvas& Canvas::rect(int x, int y, int w, int h, Color c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) at(i, j) = c.a == 255 ? c : mixColor(at(i, j), {c.r, c.g, c.b, 255}, c.a / 255.0f);
  return *this;
}
Canvas& Canvas::frame(int x, int y, int w, int h, Color l, Color d) {
  rect(x, y, w, 1, l);
  rect(x, y, 1, h, l);
  rect(x, y + h - 1, w, 1, d);
  rect(x + w - 1, y, 1, h, d);
  return *this;
}
Canvas& Canvas::line(int x0, int y0, int x1, int y1, Color c) {
  int n = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
  for (int i = 0; i <= n; i++) {
    float t = n ? (float)i / n : 0;
    rect((int)std::lround(mixf((float)x0, (float)x1, t)), (int)std::lround(mixf((float)y0, (float)y1, t)), 1, 1, c);
  }
  return *this;
}
Canvas& Canvas::disc(float cx, float cy, float r, Color c) {
  for (int y = (int)(cy - r - 1); y <= cy + r + 1; y++)
    for (int x = (int)(cx - r - 1); x <= cx + r + 1; x++)
      if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) rect(x, y, 1, 1, c);
  return *this;
}
Canvas& Canvas::noise(float amount, uint32_t seed) {
  return shade([&](int x, int y, Color c) { return mulColor(c, 1.0f + (hash2(x, y, seed) - 0.5f) * 2.0f * amount); });
}
Canvas& Canvas::stains(Color c, float threshold, float strength, int period, uint32_t seed) {
  return shade([&](int x, int y, Color o) {
    float n = tileFbm((float)x / w_, (float)y / h_, period, 3, seed);
    return mixColor(o, c, saturate((n - threshold) / (1.0f - threshold) * 2.0f) * strength);
  });
}
Canvas& Canvas::streaks(Color c, int count, int maxLen, float strength, uint32_t seed) {
  Rng r(seed);
  for (int i = 0; i < count; i++) {
    int x = r.below(w_), y = r.below(h_), len = 3 + r.below(maxLen);
    for (int j = 0; j < len; j++) {
      Color& o = at(x, y + j);
      o = mixColor(o, c, strength * (1.0f - (float)j / len));
    }
  }
  return *this;
}
Canvas& Canvas::text(const std::string& s, int x, int y, Color c, int scale) {
  rasterText(s, [&](int px, int py) { rect(x + px * scale, y + py * scale, scale, scale, c); });
  return *this;
}
Canvas& Canvas::blit(const Canvas& src, int x, int y) {
  for (int j = 0; j < src.h(); j++)
    for (int i = 0; i < src.w(); i++) {
      Color c = src.get(i, j);
      if (c.a) at(x + i, y + j) = c;
    }
  return *this;
}

// Median cut, then nearest palette entry. Transparent pixels are left alone.
Canvas& Canvas::quantize(int colors) {
  std::vector<Color> all;
  for (Color c : px_)
    if (c.a > 127) all.push_back(c);
  if (all.empty()) return *this;
  std::vector<std::vector<Color>> boxes{all};
  auto spread = [](const std::vector<Color>& b, int* axis) {
    int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
    for (Color c : b) {
      int v[3] = {c.r, c.g, c.b};
      for (int i = 0; i < 3; i++) lo[i] = std::min(lo[i], v[i]), hi[i] = std::max(hi[i], v[i]);
    }
    int best = 0;
    for (int i = 1; i < 3; i++)
      if (hi[i] - lo[i] > hi[best] - lo[best]) best = i;
    *axis = best;
    return hi[best] - lo[best];
  };
  while ((int)boxes.size() < colors) {
    int pick = -1, bestS = 0, axis = 0;
    for (size_t i = 0; i < boxes.size(); i++) {
      int ax, s = spread(boxes[i], &ax);
      if (boxes[i].size() > 1 && s > bestS) bestS = s, pick = (int)i, axis = ax;
    }
    if (pick < 0) break;
    auto& b = boxes[pick];
    auto key = [axis](Color c) { return axis == 0 ? c.r : axis == 1 ? c.g : c.b; };
    std::stable_sort(b.begin(), b.end(), [&](Color x, Color y) { return key(x) < key(y); });
    size_t mid = b.size() / 2;
    std::vector<Color> hi(b.begin() + mid, b.end());
    b.resize(mid);
    boxes.push_back(hi);
  }
  std::vector<Color> pal;
  for (auto& b : boxes) {
    long r = 0, g = 0, bl = 0;
    for (Color c : b) r += c.r, g += c.g, bl += c.b;
    long n = (long)b.size();
    pal.push_back({(unsigned char)(r / n), (unsigned char)(g / n), (unsigned char)(bl / n), 255});
  }
  for (Color& c : px_) {
    if (c.a <= 127) continue;
    int bd = 1 << 30;
    Color best = c;
    for (Color p : pal) {
      int d = (p.r - c.r) * (p.r - c.r) + (p.g - c.g) * (p.g - c.g) + (p.b - c.b) * (p.b - c.b);
      if (d < bd) bd = d, best = p;
    }
    c = best;
  }
  return *this;
}

Image Canvas::image() const {
  Image img{};
  img.width = w_;
  img.height = h_;
  img.mipmaps = 1;
  img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
  img.data = MemAlloc(w_ * h_ * 4);
  std::copy(px_.begin(), px_.end(), (Color*)img.data);
  return img;
}

Texture2D Canvas::upload(bool repeat) const {
  Image img = image();
  Texture2D t = LoadTextureFromImage(img);
  UnloadImage(img);
  SetTextureFilter(t, TEXTURE_FILTER_POINT);
  SetTextureWrap(t, repeat ? TEXTURE_WRAP_REPEAT : TEXTURE_WRAP_CLAMP);
  return t;
}

}  // namespace eng
