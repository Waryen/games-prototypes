// Camera shots and smooth transitions between them.
#pragma once

#include "eng/collision.hpp"

namespace eng {

struct CameraShot {
  Vector3 pos{0, 10, 8};
  Vector3 target{};
  float fov = 42;
};

// High camera looking north and down at the focus point (classic MGS framing).
CameraShot overheadShot(Vector3 focus, float pitchDeg, float distance, float fov = 42);
CameraShot firstPersonShot(Vector3 eye, float yaw, float pitch, float fov = 62);
// Low camera used when the character stands with the back against a wall. `side` is -1 or +1 along the
// wall; when `corner` is set the camera slides further to show what is behind the edge.
CameraShot wallShot(const CollisionWorld& world, Vector3 feet, Vector3 wallNormal, float side, bool corner);

class CameraRig {
 public:
  void snap(const CameraShot& s) { cur_ = s; }
  void follow(const CameraShot& s, float dt, float rate = 6.0f);
  void shake(float amount) { shake_ = std::fmax(shake_, amount); }
  Camera3D camera() const;
  const CameraShot& shot() const { return cur_; }

 private:
  CameraShot cur_{};
  float shake_ = 0, time_ = 0;
};

}  // namespace eng
