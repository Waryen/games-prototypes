#include "eng/nav.hpp"

#include <algorithm>
#include <queue>

namespace eng {

void NavGrid::build(const CollisionWorld& w, float cell, float radius, float height) {
  cell_ = cell;
  cols_ = (int)(w.width() / cell);
  rows_ = (int)(w.depth() / cell);
  height_.assign(cols_ * rows_ * kLayers, -1.0f);
  std::vector<Floor> floors;
  for (int z = 0; z < rows_; z++)
    for (int x = 0; x < cols_; x++) {
      float px = (x + 0.5f) * cell, pz = (z + 0.5f) * cell;
      w.floorsAt(px, pz, floors);
      int l = 0;
      for (size_t i = 0; i < floors.size() && l < kLayers; i++) {
        float y = floors[i].y;
        if (i + 1 < floors.size() && floors[i + 1].y - y < height) continue;  // no headroom
        if (w.blocked({px, y + 0.42f, pz}, radius, height - 0.42f, SolidMove, SolidDoor)) continue;
        height_[id(x, z, l++)] = y;
      }
    }
}

Vector3 NavGrid::posOf(int n) const {
  int c = n / kLayers;
  return {(c % cols_ + 0.5f) * cell_, height_[n], (c / cols_ + 0.5f) * cell_};
}

int NavGrid::nearest(Vector3 p, float maxDist) const {
  int cx = (int)(p.x / cell_), cz = (int)(p.z / cell_), r = (int)std::ceil(maxDist / cell_);
  int best = -1;
  float bd = 1e9f;
  for (int z = std::max(0, cz - r); z <= std::min(rows_ - 1, cz + r); z++)
    for (int x = std::max(0, cx - r); x <= std::min(cols_ - 1, cx + r); x++)
      for (int l = 0; l < kLayers; l++) {
        int n = id(x, z, l);
        if (height_[n] < 0) continue;
        Vector3 q = posOf(n);
        float d = distXZ(p, q) + std::fabs(p.y - q.y) * 2.0f;
        if (d < bd) bd = d, best = n;
      }
  return bd <= maxDist * 1.5f + 0.5f ? best : -1;
}

Vector3 NavGrid::snap(Vector3 p) const {
  int n = nearest(p, 3.0f);
  return n < 0 ? p : posOf(n);
}

Vector3 NavGrid::randomNear(Vector3 p, float minR, float maxR, Rng& rng) const {
  for (int i = 0; i < 24; i++) {
    float a = rng.range(-kPi, kPi), r = rng.range(minR, maxR);
    int n = nearest({p.x + std::sin(a) * r, p.y, p.z + std::cos(a) * r}, 0.5f);
    if (n >= 0) return posOf(n);
  }
  return snap(p);
}

// Walks the segment cell by cell, following the floor height.
bool NavGrid::straight(int a, int b) const {
  Vector3 p = posOf(a), q = posOf(b);
  float len = distXZ(p, q);
  int n = (int)std::ceil(len / (cell_ * 0.4f));
  float y = p.y;
  for (int i = 1; i <= n; i++) {
    float t = (float)i / n;
    int cx = (int)(mixf(p.x, q.x, t) / cell_), cz = (int)(mixf(p.z, q.z, t) / cell_);
    bool ok = false;
    for (int l = 0; l < kLayers && !ok; l++) {
      float h = height_[id(cx, cz, l)];
      if (h >= 0 && std::fabs(h - y) < 0.45f) ok = true, y = h;
    }
    if (!ok) return false;
  }
  return std::fabs(y - q.y) < 0.45f;
}

std::vector<Vector3> NavGrid::findPath(Vector3 from, Vector3 to) const {
  int s = nearest(from, 1.5f), g = nearest(to, 2.5f);
  if (s < 0 || g < 0) return {};
  if (s == g) return {posOf(g)};
  static thread_local std::vector<float> cost;
  static thread_local std::vector<int> prev;
  cost.assign(height_.size(), 1e9f);
  prev.assign(height_.size(), -1);
  Vector3 gp = posOf(g);
  auto h = [&](int n) {
    Vector3 p = posOf(n);
    float dx = std::fabs(p.x - gp.x), dz = std::fabs(p.z - gp.z);
    return std::max(dx, dz) + 0.414f * std::min(dx, dz);
  };
  using Item = std::pair<float, int>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
  cost[s] = 0;
  open.push({h(s), s});
  while (!open.empty()) {
    auto [f, n] = open.top();
    open.pop();
    if (n == g) break;
    if (f > cost[n] + h(n) + 1e-3f) continue;
    int c = n / kLayers, cx = c % cols_, cz = c / cols_;
    float y = height_[n];
    auto link = [&](int x, int z) {
      if (x < 0 || z < 0 || x >= cols_ || z >= rows_) return -1;
      for (int l = 0; l < kLayers; l++) {
        float hh = height_[id(x, z, l)];
        if (hh >= 0 && std::fabs(hh - y) < 0.45f) return id(x, z, l);
      }
      return -1;
    };
    for (int dz = -1; dz <= 1; dz++)
      for (int dx = -1; dx <= 1; dx++) {
        if (!dx && !dz) continue;
        int m = link(cx + dx, cz + dz);
        if (m < 0) continue;
        if (dx && dz && (link(cx + dx, cz) < 0 || link(cx, cz + dz) < 0)) continue;
        float nc = cost[n] + cell_ * (dx && dz ? 1.414f : 1.0f);
        if (nc < cost[m] - 1e-4f) {
          cost[m] = nc;
          prev[m] = n;
          open.push({nc + h(m), m});
        }
      }
  }
  if (prev[g] < 0) return {};
  std::vector<int> raw;
  for (int n = g; n >= 0; n = prev[n]) raw.push_back(n);
  std::reverse(raw.begin(), raw.end());
  std::vector<Vector3> out;
  size_t i = 0;
  while (i + 1 < raw.size()) {
    size_t j = std::min(raw.size() - 1, i + 40);
    while (j > i + 1 && !straight(raw[i], raw[j])) j--;
    out.push_back(posOf(raw[j]));
    i = j;
  }
  return out;
}

}  // namespace eng
