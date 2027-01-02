#include "eng/camera.hpp"

namespace eng {

CameraShot overheadShot(Vector3 f, float pitchDeg, float dist, float fov) {
  float p = pitchDeg * DEG2RAD;
  Vector3 t{f.x, f.y + 0.7f, f.z};
  return {{t.x, t.y + std::sin(p) * dist, t.z + std::cos(p) * dist}, t, fov};
}

CameraShot firstPersonShot(Vector3 eye, float yaw, float pitch, float fov) {
  Vector3 d{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
  return {eye, eye + d, fov};
}

CameraShot wallShot(const CollisionWorld& w, Vector3 feet, Vector3 n, float side, bool corner) {
  Vector3 t{n.z * side, 0, -n.x * side};  // along the wall
  Vector3 chest = feet + Vector3{0, 1.15f, 0};
  Vector3 pos, target;
  if (corner) {
    pos = chest + n * 2.1f - t * 1.5f + Vector3{0, 0.45f, 0};
    target = chest + t * 1.5f - n * 0.5f - Vector3{0, 0.15f, 0};
  } else {
    pos = chest + n * 2.3f - t * 1.9f + Vector3{0, 0.5f, 0};
    target = chest + t * 1.1f + n * 0.1f - Vector3{0, 0.1f, 0};
  }
  RayHit h = w.raycast(chest, pos, SolidShot);
  if (h.hit) pos = mix3(chest, pos, std::fmax(0.25f, h.t - 0.12f));
  return {pos, target, 56};
}

void CameraRig::follow(const CameraShot& s, float dt, float rate) {
  float k = damp(rate, dt);
  cur_.pos = mix3(cur_.pos, s.pos, k);
  cur_.target = mix3(cur_.target, s.target, k);
  cur_.fov = mixf(cur_.fov, s.fov, k);
  shake_ = std::fmax(0.0f, shake_ - dt * 1.6f);
  time_ += dt;
}

Camera3D CameraRig::camera() const {
  Camera3D c{};
  Vector3 j{std::sin(time_ * 71.0f) * shake_ * 0.15f, std::sin(time_ * 93.0f) * shake_ * 0.15f, 0};
  c.position = cur_.pos + j;
  c.target = cur_.target + j;
  c.up = {0, 1, 0};
  Vector3 d = c.target - c.position;
  if (std::fabs(d.x) + std::fabs(d.z) < 0.01f) c.up = {0, 0, -1};
  c.fovy = cur_.fov;
  c.projection = CAMERA_PERSPECTIVE;
  return c;
}

}  // namespace eng
