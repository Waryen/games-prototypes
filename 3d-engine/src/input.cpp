#include "eng/input.hpp"

#include <algorithm>

namespace eng {

void Input::bind(int action, std::vector<int> keys, int pad) { binds_[action] = {std::move(keys), pad}; }

void Input::setKey(int key, bool d) {
  if (d) vkeys_.insert(key);
  else vkeys_.erase(key);
}

void Input::setTouch(int action, bool d) {
  if (d) touched_.insert(action);
  else touched_.erase(action);
}

bool Input::keyDown(int key) const { return virtual_ ? vkeys_.count(key) > 0 : IsKeyDown(key); }

bool Input::down(int action) const {
  auto it = binds_.find(action);
  if (it == binds_.end()) return false;
  if (touched_.count(action)) return true;
  for (int k : it->second.keys)
    if (keyDown(k)) return true;
  return !virtual_ && it->second.pad >= 0 && IsGamepadAvailable(0) && IsGamepadButtonDown(0, it->second.pad);
}

void Input::poll() {
  for (auto& [action, b] : binds_) {
    bool d = down(action), was = wasDown_.count(action) > 0;
    if (d && !was) pressed_.insert(action);
    if (d) wasDown_.insert(action);
    else wasDown_.erase(action);
  }
  if (!virtual_) {
    Vector2 m = GetMouseDelta();
    look_.x += m.x * 0.0022f;
    look_.y += m.y * 0.0022f;
    if (IsGamepadAvailable(0)) {
      float x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X), y = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y);
      if (std::fabs(x) > 0.15f) look_.x += x * 0.045f;
      if (std::fabs(y) > 0.15f) look_.y += y * 0.035f;
    }
  }
}

Vector2 Input::move(int up, int dn, int left, int right) const {
  Vector2 v{(down(right) ? 1.0f : 0.0f) - (down(left) ? 1.0f : 0.0f), (down(dn) ? 1.0f : 0.0f) - (down(up) ? 1.0f : 0.0f)};
  if (!virtual_ && IsGamepadAvailable(0)) {
    float x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X), y = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
    if (x * x + y * y > 0.06f) v = {x, y};
  }
  if (touchStick_.x != 0 || touchStick_.y != 0) v = touchStick_;
  float l = std::sqrt(v.x * v.x + v.y * v.y);
  if (l > 1.0f) v = {v.x / l, v.y / l};
  return v;
}

bool Input::padActive() const {
  if (virtual_ || !IsGamepadAvailable(0)) return false;
  for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++)
    if (IsGamepadButtonDown(0, b)) return true;
  for (int a = GAMEPAD_AXIS_LEFT_X; a <= GAMEPAD_AXIS_RIGHT_Y; a++)
    if (std::fabs(GetGamepadAxisMovement(0, a)) > 0.3f) return true;
  return false;
}

Vector2 Input::lookDelta() {
  Vector2 v = look_;
  look_ = {};
  return v;
}

int Input::keyFromName(const std::string& n) {
  std::string s = n;
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::toupper(c); });
  if (s.size() == 1 && s[0] >= 'A' && s[0] <= 'Z') return KEY_A + (s[0] - 'A');
  static const std::map<std::string, int> m = {
      {"SPACE", KEY_SPACE}, {"ENTER", KEY_ENTER}, {"ESC", KEY_ESCAPE}, {"TAB", KEY_TAB},   {"SHIFT", KEY_LEFT_SHIFT},
      {"UP", KEY_UP},       {"DOWN", KEY_DOWN},   {"LEFT", KEY_LEFT},  {"RIGHT", KEY_RIGHT}, {"F2", KEY_F2},
      {"F3", KEY_F3},       {"F11", KEY_F11}};
  auto it = m.find(s);
  return it == m.end() ? 0 : it->second;
}

}  // namespace eng
