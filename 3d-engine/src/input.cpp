#include "engine/engine.hpp"

#include <cstring>

namespace eng {

void Input::beginFrame() {
  std::memset(pressed_, 0, sizeof(pressed_));
  gamepad_ = IsGamepadAvailable(0);
  if (virtual_) {
    for (int i = 0; i < 512; i++) {
      if (vPressed_[i]) pressed_[i] = true;
      vPressed_[i] = false;
    }
    return;
  }
  for (int i = 0; i < 512; i++) {
    if (IsKeyPressed(i)) pressed_[i] = true;
  }
  if (gamepad_) {
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) pressed_[KEY_SPACE] = true;
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) pressed_[KEY_E] = true;
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) pressed_[KEY_F] = true;
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP)) pressed_[KEY_V] = true;
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT)) pressed_[KEY_ESCAPE] = true;
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) pressed_[KEY_C] = true;
  }
}

void Input::endFrame() {}

void Input::injectDown(int key, bool down) {
  if (key < 0 || key >= 512) return;
  if (down && !vDown_[key]) vPressed_[key] = true;
  vDown_[key] = down;
}

void Input::injectPress(int key) {
  if (key < 0 || key >= 512) return;
  vPressed_[key] = true;
  vDown_[key] = true;
}

bool Input::down(int key) const {
  if (key < 0 || key >= 512) return false;
  if (virtual_) return vDown_[key];
  if (IsKeyDown(key)) return true;
  if (!gamepad_) return false;
  if (key == KEY_W || key == KEY_UP) return GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y) < -0.35f;
  if (key == KEY_S || key == KEY_DOWN) return GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y) > 0.35f;
  if (key == KEY_A || key == KEY_LEFT) return GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X) < -0.35f;
  if (key == KEY_D || key == KEY_RIGHT) return GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X) > 0.35f;
  if (key == KEY_LEFT_SHIFT) return IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN);
  if (key == KEY_SPACE) return IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  if (key == KEY_E) return IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
  if (key == KEY_C) return IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
  return false;
}

bool Input::pressed(int key) const {
  if (key < 0 || key >= 512) return false;
  return pressed_[key];
}

Vector2 Input::moveAxis() const {
  float x = 0, y = 0;
  if (down(KEY_A) || down(KEY_LEFT)) x -= 1;
  if (down(KEY_D) || down(KEY_RIGHT)) x += 1;
  if (down(KEY_W) || down(KEY_UP)) y -= 1;
  if (down(KEY_S) || down(KEY_DOWN)) y += 1;
  if (!virtual_ && gamepad_) {
    float gx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
    float gy = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
    if (std::fabs(gx) > 0.2f) x = gx;
    if (std::fabs(gy) > 0.2f) y = gy;
  }
  float len = std::sqrt(x * x + y * y);
  if (len > 1.0f) {
    x /= len;
    y /= len;
  }
  return Vector2{x, y};
}

Vector2 Input::lookAxis() const {
  float x = 0, y = 0;
  if (down(KEY_LEFT)) x -= 1;
  if (down(KEY_RIGHT)) x += 1;
  if (down(KEY_UP)) y -= 1;
  if (down(KEY_DOWN)) y += 1;
  if (!virtual_ && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    Vector2 d = GetMouseDelta();
    x += d.x * 0.04f;
    y += d.y * 0.04f;
  }
  if (!virtual_ && gamepad_) {
    float gx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X);
    float gy = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y);
    if (std::fabs(gx) > 0.2f) x = gx;
    if (std::fabs(gy) > 0.2f) y = gy;
  }
  return Vector2{x, y};
}

}  // namespace eng
