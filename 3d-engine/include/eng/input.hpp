// Action-based input. Keys are physical positions (GLFW), so WASD bindings land on ZQSD on an
// AZERTY keyboard. Virtual keys let a test script play the game through the very same path.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "eng/math.hpp"

namespace eng {

class Input {
 public:
  void bind(int action, std::vector<int> keys, int padButton = -1);
  void setVirtual(bool on) { virtual_ = on; }
  void setKey(int key, bool down);  // virtual mode only

  // Call once per rendered frame: edges are latched until a fixed step consumes them.
  void poll();
  // Call after each fixed step.
  void endStep() { pressed_.clear(); }

  bool down(int action) const;
  bool pressed(int action) const { return pressed_.count(action) > 0; }
  // Left stick / direction actions, length <= 1. y grows towards the camera (south).
  Vector2 move(int up, int downA, int left, int right) const;
  Vector2 lookDelta();  // mouse + right stick + drags since the last call

  // Fed by TouchControls, on top of the keyboard and the gamepad.
  void setTouch(int action, bool down);
  void setTouchStick(Vector2 v) { touchStick_ = v; }
  void addLook(Vector2 v) { look_ = {look_.x + v.x, look_.y + v.y}; }
  // Presses an action once, as if a key had been hit: tapped menu entries.
  void inject(int action) { pressed_.insert(action); }

  // A button or a stick of the gamepad is being used right now.
  bool padActive() const;

  static int keyFromName(const std::string& name);

 private:
  struct Binding {
    std::vector<int> keys;
    int pad = -1;
  };
  bool keyDown(int key) const;
  std::map<int, Binding> binds_;
  std::set<int> vkeys_, touched_, pressed_, wasDown_;
  Vector2 look_{}, touchStick_{};
  bool virtual_ = false;
};

}  // namespace eng
