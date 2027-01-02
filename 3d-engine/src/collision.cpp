#include "engine/engine.hpp"

#include <algorithm>
#include <limits>

namespace eng {

bool pointInAABB(Vector3 p, const AABB& box) {
  return p.x >= box.min.x && p.x <= box.max.x && p.y >= box.min.y && p.y <= box.max.y && p.z >= box.min.z &&
         p.z <= box.max.z;
}

bool segmentHitsAABB(Vector3 a, Vector3 b, const AABB& box) {
  Vector3 d = vsub(b, a);
  float tmin = 0.0f, tmax = 1.0f;
  auto clip = [&](float p, float q) {
    if (std::fabs(p) < 1e-8f) return q >= 0.0f;
    float r = q / p;
    if (p < 0.0f) {
      if (r > tmax) return false;
      if (r > tmin) tmin = r;
    } else {
      if (r < tmin) return false;
      if (r < tmax) tmax = r;
    }
    return true;
  };
  if (!clip(-d.x, a.x - box.min.x)) return false;
  if (!clip(d.x, box.max.x - a.x)) return false;
  if (!clip(-d.y, a.y - box.min.y)) return false;
  if (!clip(d.y, box.max.y - a.y)) return false;
  if (!clip(-d.z, a.z - box.min.z)) return false;
  if (!clip(d.z, box.max.z - a.z)) return false;
  return tmax >= tmin;
}

bool lineOfSight(Vector3 a, Vector3 b, const std::vector<AABB>& boxes) {
  for (const AABB& box : boxes) {
    if (segmentHitsAABB(a, b, box)) return false;
  }
  return true;
}

RayHit raycastAABBs(Vector3 origin, Vector3 dir, float maxDist, const std::vector<AABB>& boxes) {
  Vector3 nd = vnorm(dir);
  Vector3 end = vadd(origin, vscale(nd, maxDist));
  RayHit best;
  best.dist = maxDist;
  for (int i = 0; i < (int)boxes.size(); i++) {
    const AABB& box = boxes[i];
    if (!segmentHitsAABB(origin, end, box)) continue;
    // Approximate hit distance by walking the segment.
    float lo = 0, hi = maxDist;
    for (int k = 0; k < 12; k++) {
      float mid = (lo + hi) * 0.5f;
      Vector3 p = vadd(origin, vscale(nd, mid));
      if (pointInAABB(p, box) || segmentHitsAABB(origin, p, box)) hi = mid;
      else lo = mid;
    }
    if (hi < best.dist) {
      best.hit = true;
      best.dist = hi;
      best.point = vadd(origin, vscale(nd, hi));
      best.index = i;
      Vector3 p = best.point;
      float dx0 = std::fabs(p.x - box.min.x), dx1 = std::fabs(p.x - box.max.x);
      float dy0 = std::fabs(p.y - box.min.y), dy1 = std::fabs(p.y - box.max.y);
      float dz0 = std::fabs(p.z - box.min.z), dz1 = std::fabs(p.z - box.max.z);
      float m = std::min({dx0, dx1, dy0, dy1, dz0, dz1});
      if (m == dx0) best.normal = {-1, 0, 0};
      else if (m == dx1) best.normal = {1, 0, 0};
      else if (m == dy0) best.normal = {0, -1, 0};
      else if (m == dy1) best.normal = {0, 1, 0};
      else if (m == dz0) best.normal = {0, 0, -1};
      else best.normal = {0, 0, 1};
    }
  }
  return best;
}

bool inVisionCone(Vector3 origin, float yaw, Vector3 target, float range, float halfFov) {
  float dx = target.x - origin.x;
  float dz = target.z - origin.z;
  float dist = std::sqrt(dx * dx + dz * dz);
  if (dist > range) return false;
  if (dist < 1e-4f) return true;
  float ang = std::atan2(dx, dz);
  return std::fabs(wrapAngle(ang - yaw)) <= halfFov;
}

WallNear nearestWall(Vector3 p, const std::vector<AABB>& boxes) {
  WallNear best;
  for (int i = 0; i < (int)boxes.size(); i++) {
    const AABB& box = boxes[i];
    if (p.y + 0.2f < box.min.y || p.y > box.max.y) continue;
    float cx = clampf(p.x, box.min.x, box.max.x);
    float cz = clampf(p.z, box.min.z, box.max.z);
    float dx = p.x - cx;
    float dz = p.z - cz;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < best.dist) {
      best.dist = dist;
      best.index = i;
      if (dist > 1e-5f) {
        best.normal = {dx / dist, 0, dz / dist};
      } else {
        best.normal = {0, 0, 1};
      }
    }
  }
  return best;
}

Vector3 resolveCapsuleAABBs(Vector3 pos, float radius, float height, const std::vector<AABB>& boxes, int iterations) {
  Vector3 p = pos;
  for (int n = 0; n < iterations; n++) {
    for (const AABB& box : boxes) {
      float capMinY = p.y + 0.05f;
      float capMaxY = p.y + height;
      if (capMaxY < box.min.y || capMinY > box.max.y) continue;
      float cx = clampf(p.x, box.min.x, box.max.x);
      float cz = clampf(p.z, box.min.z, box.max.z);
      float dx = p.x - cx;
      float dz = p.z - cz;
      float distSq = dx * dx + dz * dz;
      if (distSq >= radius * radius) continue;
      if (distSq < 1e-8f) {
        float left = p.x - box.min.x;
        float right = box.max.x - p.x;
        float top = p.z - box.min.z;
        float bot = box.max.z - p.z;
        float m = std::min({left, right, top, bot});
        if (m == left) p.x = box.min.x - radius;
        else if (m == right) p.x = box.max.x + radius;
        else if (m == top) p.z = box.min.z - radius;
        else p.z = box.max.z + radius;
      } else {
        float dist = std::sqrt(distSq);
        float push = (radius - dist) / dist;
        p.x += dx * push;
        p.z += dz * push;
      }
    }
  }
  return p;
}

float groundHeight(float x, float z, float feetY, const std::vector<AABB>& platforms, float maxStep) {
  float best = 0.0f;
  for (const AABB& box : platforms) {
    if (x < box.min.x - 0.05f || x > box.max.x + 0.05f || z < box.min.z - 0.05f || z > box.max.z + 0.05f) continue;
    float top = box.max.y;
    if (top <= feetY + maxStep && top >= best) best = top;
  }
  return best;
}

bool ceilingBlocks(Vector3 pos, float radius, float height, const std::vector<AABB>& ceilings) {
  Vector3 head{pos.x, pos.y + height, pos.z};
  for (const AABB& box : ceilings) {
    float cx = clampf(head.x, box.min.x, box.max.x);
    float cz = clampf(head.z, box.min.z, box.max.z);
    float dx = head.x - cx;
    float dz = head.z - cz;
    if (dx * dx + dz * dz > radius * radius) continue;
    if (head.y > box.min.y && pos.y < box.max.y) return true;
  }
  return false;
}

}  // namespace eng
