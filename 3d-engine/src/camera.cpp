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
  cam.position = {focus.x, focus.y + 7.4f, focus.z + 5.6f};
  cam.target = {focus.x, focus.y + 0.85f, focus.z};
  cam.up = {0, 1, 0};
  cam.fovy = 46.0f;
}

void CameraRig::followHigh(Vector3 focus, float dt, float lag) {
  Vector3 desiredPos{focus.x, focus.y + 7.4f, focus.z + 5.6f};
  Vector3 desiredTgt{focus.x, focus.y + 0.85f, focus.z};
  float t = 1.0f - std::exp(-lag * dt);
  cam.position = vlerp(cam.position, desiredPos, t);
  cam.target = vlerp(cam.target, desiredTgt, t);
  cam.up = {0, 1, 0};
  cam.fovy = 46.0f;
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
