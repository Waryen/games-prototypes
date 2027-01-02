// Static collision world: axis-aligned solids, ramps, and a ground plane at y = 0.
// Each solid declares what it stops (movement, sight, bullets) and whether its top is a floor.
#pragma once

#include <cstdint>
#include <vector>

#include "eng/math.hpp"

namespace eng {

enum SolidFlags : uint32_t {
  SolidMove = 1,
  SolidSight = 2,
  SolidShot = 4,
  SolidFloor = 8,
  SolidDoor = 16,  // ignored by the navigation builder
  SolidFull = SolidMove | SolidSight | SolidShot
};

struct Box3 {
  Vector3 min, max;
};
inline Box3 boxAt(Vector3 base, Vector3 size) {  // base = centre of the bottom face
  return {{base.x - size.x / 2, base.y, base.z - size.z / 2}, {base.x + size.x / 2, base.y + size.y, base.z + size.z / 2}};
}

struct Solid {
  Box3 box{};
  uint32_t flags = SolidFull;
  int material = 0;
  bool enabled = true;
};

enum class RampDir { PosX, NegX, PosZ, NegZ };  // direction in which the ramp climbs
struct Ramp {
  float x0, z0, x1, z1;
  RampDir dir;
  float y0, y1;
  int material = 0;
  bool contains(float x, float z) const { return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
  float heightAt(float x, float z) const;
};

struct RayHit {
  bool hit = false;
  float t = 1.0f;  // fraction of the segment
  Vector3 point{};
  Vector3 normal{};
  int solid = -1;
};

struct Floor {
  float y = 0;
  int material = 0;
};

class CollisionWorld {
 public:
  void reset(float width, float depth);
  int add(const Solid& s);
  void add(const Ramp& r) { ramps_.push_back(r); }
  void setEnabled(int id, bool on) { solids_[id].enabled = on; }
  // Ground-plane material per 1 m cell.
  void setGround(int cx, int cz, int material) { ground_[cz * cols_ + cx] = material; }
  const Solid& solid(int id) const { return solids_[id]; }
  float width() const { return (float)cols_; }
  float depth() const { return (float)rows_; }

  // Slides a vertical capsule along solids. Obstacles lower than `step` are climbed.
  Vector3 move(Vector3 pos, Vector3 delta, float radius, float height, float step = 0.42f) const;
  bool blocked(Vector3 pos, float radius, float height, uint32_t flags = SolidMove, uint32_t ignore = 0) const;
  // Highest floor at (x, z) not above maxY.
  Floor floorAt(float x, float z, float maxY) const;
  // Every distinct floor at (x, z), lowest first.
  void floorsAt(float x, float z, std::vector<Floor>& out) const;
  RayHit raycast(Vector3 a, Vector3 b, uint32_t flags) const;
  bool clear(Vector3 a, Vector3 b, uint32_t flags = SolidSight) const { return !raycast(a, b, flags).hit; }

 private:
  void query(float x0, float z0, float x1, float z1, std::vector<int>& out) const;
  int cols_ = 0, rows_ = 0;
  std::vector<Solid> solids_;
  std::vector<Ramp> ramps_;
  std::vector<int> ground_;
  std::vector<std::vector<int>> grid_;
  mutable std::vector<uint32_t> stamp_;
  mutable uint32_t tick_ = 0;
};

// True when target lies inside a horizontal vision cone (ignores obstacles).
bool inCone(Vector3 eye, float yaw, Vector3 target, float range, float halfAngle);

}  // namespace eng
