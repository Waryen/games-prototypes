// Grid navigation that understands stacked floors: each cell can hold several walkable
// heights (ground, catwalk, ramp) linked when the height difference is small.
#pragma once

#include <vector>

#include "eng/collision.hpp"

namespace eng {

class NavGrid {
 public:
  void build(const CollisionWorld& world, float cell, float radius, float height);
  // Waypoints from a to b (b included), smoothed. Empty when unreachable.
  std::vector<Vector3> findPath(Vector3 a, Vector3 b) const;
  bool walkable(Vector3 p) const { return nearest(p, 0.6f) >= 0; }
  // Closest walkable point, or the input itself when there is none around.
  Vector3 snap(Vector3 p) const;
  // Random reachable point around a position.
  Vector3 randomNear(Vector3 p, float minR, float maxR, Rng& rng) const;

 private:
  static constexpr int kLayers = 3;
  int id(int cx, int cz, int l) const { return (cz * cols_ + cx) * kLayers + l; }
  int nearest(Vector3 p, float maxDist) const;
  Vector3 posOf(int node) const;
  bool straight(int a, int b) const;
  int cols_ = 0, rows_ = 0;
  float cell_ = 0.5f;
  std::vector<float> height_;  // NaN-free: -1 = not walkable
};

}  // namespace eng
