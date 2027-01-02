#include "engine/engine.hpp"

namespace eng {

CameraRig::CameraRig() {
  cam.position = {0, 10, 8};
  cam.target = {0, 1, 0};
  cam.up = {0, 1, 0};
  cam.fovy = 48.0f;
  cam.projection = CAMERA_PERSPECTIVE;
}

void CameraRig::snapHigh(Vector3 focus) {
  cam.position = {focus.x, focus.y + 4.6f, focus.z + 3.4f};
  cam.target = {focus.x, focus.y + 1.15f, focus.z};
  cam.up = {0, 1, 0};
  cam.fovy = 40.0f;
}

void CameraRig::followHigh(Vector3 focus, float dt, float lag) { followClose(focus, dt, lag); }

void CameraRig::followClose(Vector3 focus, float dt, float lag) {
  Vector3 desiredPos{focus.x, focus.y + 4.6f, focus.z + 3.4f};
  Vector3 desiredTgt{focus.x, focus.y + 1.15f, focus.z};
  float t = 1.0f - std::exp(-lag * dt);
  cam.position = vlerp(cam.position, desiredPos, t);
  cam.target = vlerp(cam.target, desiredTgt, t);
  cam.up = {0, 1, 0};
  cam.fovy = 42.0f;
}

void CameraRig::wallHugView(Vector3 focus, Vector3 wallNormal, float peek, float dt) {
  // Side view along the wall so the player can see around the corner.
  Vector3 tangent{-wallNormal.z, 0, wallNormal.x};
  Vector3 desiredPos = vadd(focus, vadd(vscale(wallNormal, 1.6f), vadd(vscale(tangent, 2.4f + peek * 1.4f), {0, 2.3f, 0})));
  Vector3 desiredTgt = vadd(focus, vadd(vscale(tangent, peek * 1.8f), {0, 1.15f, 0}));
  float t = 1.0f - std::exp(-7.0f * dt);
  cam.position = vlerp(cam.position, desiredPos, t);
  cam.target = vlerp(cam.target, desiredTgt, t);
  cam.fovy = 46.0f;
}

void CameraRig::corridorView(Vector3 focus, float yaw, float dt) {
  Vector3 back{-std::sin(yaw) * 3.2f, 3.6f, -std::cos(yaw) * 3.2f};
  Vector3 desiredPos = vadd(focus, back);
  Vector3 desiredTgt = vadd(focus, {std::sin(yaw) * 2.0f, 1.1f, std::cos(yaw) * 2.0f});
  float t = 1.0f - std::exp(-5.0f * dt);
  cam.position = vlerp(cam.position, desiredPos, t);
  cam.target = vlerp(cam.target, desiredTgt, t);
  cam.fovy = 48.0f;
}

void CameraRig::firstPerson(Vector3 eye, float yaw, float pitch) {
  cam.position = eye;
  float cp = std::cos(pitch);
  cam.target = {eye.x + std::sin(yaw) * cp, eye.y + std::sin(pitch), eye.z + std::cos(yaw) * cp};
  cam.up = {0, 1, 0};
  cam.fovy = 62.0f;
}

void CameraRig::setRoomShot(Vector3 pos, Vector3 target, float dt, float lag) {
  float t = 1.0f - std::exp(-lag * dt);
  cam.position = vlerp(cam.position, pos, t);
  cam.target = vlerp(cam.target, target, t);
}

}  // namespace eng
