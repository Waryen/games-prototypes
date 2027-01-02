#include "engine/engine.hpp"

#include <algorithm>
#include <queue>

namespace eng {

void NavGrid::build(float originX, float originZ, int cols, int rows, float cell, const std::vector<AABB>& blockers,
                    float agentRadius) {
  originX_ = originX;
  originZ_ = originZ;
  cols_ = cols;
  rows_ = rows;
  cell_ = cell;
  blocked_.assign(cols * rows, 0);
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      Vector3 p = cellCenter(c, r);
      bool block = false;
      for (const AABB& box : blockers) {
        if (box.max.y < 0.4f) continue;
        float cx = clampf(p.x, box.min.x, box.max.x);
        float cz = clampf(p.z, box.min.z, box.max.z);
        float dx = p.x - cx, dz = p.z - cz;
        if (dx * dx + dz * dz < agentRadius * agentRadius) {
          block = true;
          break;
        }
      }
      blocked_[r * cols + c] = block ? 1 : 0;
    }
  }
}

bool NavGrid::walkable(int c, int r) const {
  if (c < 0 || r < 0 || c >= cols_ || r >= rows_) return false;
  return blocked_[r * cols_ + c] == 0;
}

bool NavGrid::worldToCell(float x, float z, int& c, int& r) const {
  c = (int)std::floor((x - originX_) / cell_);
  r = (int)std::floor((z - originZ_) / cell_);
  return c >= 0 && r >= 0 && c < cols_ && r < rows_;
}

Vector3 NavGrid::cellCenter(int c, int r) const {
  return Vector3{originX_ + (c + 0.5f) * cell_, 0, originZ_ + (r + 0.5f) * cell_};
}

std::vector<Vector3> NavGrid::findPath(Vector3 from, Vector3 to) const {
  std::vector<Vector3> path;
  int sc, sr, gc, gr;
  if (!worldToCell(from.x, from.z, sc, sr) || !worldToCell(to.x, to.z, gc, gr)) {
    path.push_back(to);
    return path;
  }
  if (!walkable(sc, sr)) {
    // Snap start to nearest walkable.
    float best = 1e9f;
    int bc = sc, br = sr;
    for (int r = 0; r < rows_; r++)
      for (int c = 0; c < cols_; c++)
        if (walkable(c, r)) {
          float d = dist2xz(from.x, from.z, cellCenter(c, r).x, cellCenter(c, r).z);
          if (d < best) {
            best = d;
            bc = c;
            br = r;
          }
        }
    sc = bc;
    sr = br;
  }
  if (!walkable(gc, gr)) {
    float best = 1e9f;
    int bc = gc, br = gr;
    for (int r = 0; r < rows_; r++)
      for (int c = 0; c < cols_; c++)
        if (walkable(c, r)) {
          float d = dist2xz(to.x, to.z, cellCenter(c, r).x, cellCenter(c, r).z);
          if (d < best) {
            best = d;
            bc = c;
            br = r;
          }
        }
    gc = bc;
    gr = br;
  }

  const int N = cols_ * rows_;
  std::vector<float> gScore(N, 1e9f);
  std::vector<int> came(N, -1);
  std::vector<uint8_t> closed(N, 0);
  auto idx = [&](int c, int r) { return r * cols_ + c; };
  auto heur = [&](int c, int r) {
    return std::fabs((float)(c - gc)) + std::fabs((float)(r - gr));
  };

  using Node = std::pair<float, int>;
  std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
  int start = idx(sc, sr);
  gScore[start] = 0;
  open.push({heur(sc, sr), start});

  const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  bool found = false;
  while (!open.empty()) {
    int cur = open.top().second;
    open.pop();
    if (closed[cur]) continue;
    closed[cur] = 1;
    int cc = cur % cols_, cr = cur / cols_;
    if (cc == gc && cr == gr) {
      found = true;
      break;
    }
    for (auto& d : dirs) {
      int nc = cc + d[0], nr = cr + d[1];
      if (!walkable(nc, nr)) continue;
      if (d[0] != 0 && d[1] != 0 && (!walkable(cc + d[0], cr) || !walkable(cc, cr + d[1]))) continue;
      int ni = idx(nc, nr);
      float step = (d[0] != 0 && d[1] != 0) ? 1.414f : 1.0f;
      float ng = gScore[cur] + step;
      if (ng < gScore[ni]) {
        gScore[ni] = ng;
        came[ni] = cur;
        open.push({ng + heur(nc, nr), ni});
      }
    }
  }

  if (!found) {
    path.push_back(to);
    return path;
  }
  std::vector<int> rev;
  int cur = idx(gc, gr);
  while (cur != -1) {
    rev.push_back(cur);
    cur = came[cur];
  }
  std::reverse(rev.begin(), rev.end());
  for (int i = 1; i < (int)rev.size(); i++) {
    int c = rev[i] % cols_, r = rev[i] / cols_;
    path.push_back(cellCenter(c, r));
  }
  if (path.empty() || distxz(path.back().x, path.back().z, to.x, to.z) > 0.2f) path.push_back(to);
  return path;
}

}  // namespace eng
