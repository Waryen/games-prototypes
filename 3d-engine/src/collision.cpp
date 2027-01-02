#include "eng/collision.hpp"

#include <algorithm>

namespace eng {

float Ramp::heightAt(float x, float z) const {
  float t = 0;
  switch (dir) {
    case RampDir::PosX: t = (x - x0) / (x1 - x0); break;
    case RampDir::NegX: t = (x1 - x) / (x1 - x0); break;
    case RampDir::PosZ: t = (z - z0) / (z1 - z0); break;
    case RampDir::NegZ: t = (z1 - z) / (z1 - z0); break;
  }
  return mixf(y0, y1, saturate(t));
}

void CollisionWorld::reset(float w, float d) {
  cols_ = (int)w;
  rows_ = (int)d;
  solids_.clear();
  ramps_.clear();
  stamp_.clear();
  ground_.assign(cols_ * rows_, 0);
  grid_.assign(cols_ * rows_, {});
}

int CollisionWorld::add(const Solid& s) {
  int id = (int)solids_.size();
  solids_.push_back(s);
  stamp_.push_back(0);
  int x0 = std::max(0, (int)std::floor(s.box.min.x)), x1 = std::min(cols_ - 1, (int)std::floor(s.box.max.x));
  int z0 = std::max(0, (int)std::floor(s.box.min.z)), z1 = std::min(rows_ - 1, (int)std::floor(s.box.max.z));
  for (int z = z0; z <= z1; z++)
    for (int x = x0; x <= x1; x++) grid_[z * cols_ + x].push_back(id);
  return id;
}

void CollisionWorld::query(float x0, float z0, float x1, float z1, std::vector<int>& out) const {
  out.clear();
  tick_++;
  int cx0 = std::max(0, (int)std::floor(x0)), cx1 = std::min(cols_ - 1, (int)std::floor(x1));
  int cz0 = std::max(0, (int)std::floor(z0)), cz1 = std::min(rows_ - 1, (int)std::floor(z1));
  for (int z = cz0; z <= cz1; z++)
    for (int x = cx0; x <= cx1; x++)
      for (int id : grid_[z * cols_ + x])
        if (stamp_[id] != tick_) {
          stamp_[id] = tick_;
          if (solids_[id].enabled) out.push_back(id);
        }
}

Vector3 CollisionWorld::move(Vector3 p, Vector3 delta, float r, float h, float step) const {
  static thread_local std::vector<int> near;
  float len = std::sqrt(delta.x * delta.x + delta.z * delta.z);
  int n = std::max(1, (int)std::ceil(len / (r * 0.5f)));
  for (int k = 0; k < n; k++) {
    p.x += delta.x / n;
    p.z += delta.z / n;
    for (int it = 0; it < 3; it++) {
      bool any = false;
      query(p.x - r, p.z - r, p.x + r, p.z + r, near);
      for (int id : near) {
        const Solid& s = solids_[id];
        if (!(s.flags & SolidMove) || s.box.max.y <= p.y + step || s.box.min.y >= p.y + h) continue;
        float nx = clampf(p.x, s.box.min.x, s.box.max.x), nz = clampf(p.z, s.box.min.z, s.box.max.z);
        float dx = p.x - nx, dz = p.z - nz;
        float d2 = dx * dx + dz * dz;
        if (d2 >= r * r - 1e-7f) continue;
        any = true;
        if (d2 > 1e-8f) {
          float d = std::sqrt(d2);
          p.x = nx + dx / d * r;
          p.z = nz + dz / d * r;
        } else {  // centre inside: leave through the closest side
          float l = p.x - s.box.min.x, rr = s.box.max.x - p.x, f = p.z - s.box.min.z, b = s.box.max.z - p.z;
          float m = std::min({l, rr, f, b});
          if (m == l) p.x = s.box.min.x - r;
          else if (m == rr) p.x = s.box.max.x + r;
          else if (m == f) p.z = s.box.min.z - r;
          else p.z = s.box.max.z + r;
        }
      }
      if (!any) break;
    }
  }
  p.x = clampf(p.x, r, cols_ - r);
  p.z = clampf(p.z, r, rows_ - r);
  return p;
}

bool CollisionWorld::blocked(Vector3 p, float r, float h, uint32_t flags, uint32_t ignore) const {
  static thread_local std::vector<int> near;
  query(p.x - r, p.z - r, p.x + r, p.z + r, near);
  for (int id : near) {
    const Solid& s = solids_[id];
    if (!(s.flags & flags) || (s.flags & ignore)) continue;
    if (s.box.max.y <= p.y + 0.02f || s.box.min.y >= p.y + h) continue;
    float dx = p.x - clampf(p.x, s.box.min.x, s.box.max.x), dz = p.z - clampf(p.z, s.box.min.z, s.box.max.z);
    if (dx * dx + dz * dz < r * r - 1e-6f) return true;
  }
  return false;
}

Floor CollisionWorld::floorAt(float x, float z, float maxY) const {
  Floor f;
  int cx = std::clamp((int)x, 0, cols_ - 1), cz = std::clamp((int)z, 0, rows_ - 1);
  f.material = ground_[cz * cols_ + cx];
  for (const Ramp& r : ramps_)
    if (r.contains(x, z)) {
      float y = r.heightAt(x, z);
      if (y <= maxY && y >= f.y) f = {y, r.material};
    }
  for (int id : grid_[cz * cols_ + cx]) {
    const Solid& s = solids_[id];
    if (!s.enabled || !(s.flags & SolidFloor)) continue;
    if (x < s.box.min.x || x > s.box.max.x || z < s.box.min.z || z > s.box.max.z) continue;
    if (s.box.max.y <= maxY && s.box.max.y > f.y) f = {s.box.max.y, s.material};
  }
  return f;
}

void CollisionWorld::floorsAt(float x, float z, std::vector<Floor>& out) const {
  out.clear();
  int cx = std::clamp((int)x, 0, cols_ - 1), cz = std::clamp((int)z, 0, rows_ - 1);
  out.push_back({0.0f, ground_[cz * cols_ + cx]});
  for (const Ramp& r : ramps_)
    if (r.contains(x, z)) out.push_back({r.heightAt(x, z), r.material});
  for (int id : grid_[cz * cols_ + cx]) {
    const Solid& s = solids_[id];
    if ((s.flags & SolidFloor) && x >= s.box.min.x && x <= s.box.max.x && z >= s.box.min.z && z <= s.box.max.z)
      out.push_back({s.box.max.y, s.material});
  }
  std::sort(out.begin(), out.end(), [](const Floor& a, const Floor& b) { return a.y < b.y; });
  out.erase(std::unique(out.begin(), out.end(), [](const Floor& a, const Floor& b) { return std::fabs(a.y - b.y) < 0.1f; }),
            out.end());
}

RayHit CollisionWorld::raycast(Vector3 a, Vector3 b, uint32_t flags) const {
  RayHit best;
  best.point = b;
  Vector3 d = b - a;
  static thread_local std::vector<int> near;
  query(std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.x, b.x), std::max(a.z, b.z), near);
  for (int id : near) {
    const Solid& s = solids_[id];
    if (!(s.flags & flags)) continue;
    float t0 = 0, t1 = best.t;
    int axis = -1;
    const float o[3] = {a.x, a.y, a.z}, v[3] = {d.x, d.y, d.z};
    const float lo[3] = {s.box.min.x, s.box.min.y, s.box.min.z}, hi[3] = {s.box.max.x, s.box.max.y, s.box.max.z};
    bool ok = true;
    for (int i = 0; i < 3 && ok; i++) {
      if (std::fabs(v[i]) < 1e-8f) {
        ok = o[i] >= lo[i] && o[i] < hi[i];  // half open: no gap between two touching boxes
        continue;
      }
      float e = (lo[i] - o[i]) / v[i], x = (hi[i] - o[i]) / v[i];
      if (e > x) std::swap(e, x);
      if (e > t0) t0 = e, axis = i;
      t1 = std::min(t1, x);
      ok = t0 < t1;
    }
    if (!ok || t0 >= best.t) continue;
    best.hit = true;
    best.t = t0;
    best.solid = id;
    best.point = a + d * t0;
    best.normal = {0, 0, 0};
    if (axis == 0) best.normal.x = d.x > 0 ? -1.0f : 1.0f;
    if (axis == 1) best.normal.y = d.y > 0 ? -1.0f : 1.0f;
    if (axis == 2) best.normal.z = d.z > 0 ? -1.0f : 1.0f;
  }
  return best;
}

bool inCone(Vector3 eye, float yaw, Vector3 t, float range, float half) {
  float d = distXZ(eye, t);
  if (d > range) return false;
  if (d < 0.05f) return true;
  return std::fabs(wrapAngle(yawTo(eye, t) - yaw)) <= half;
}

}  // namespace eng
