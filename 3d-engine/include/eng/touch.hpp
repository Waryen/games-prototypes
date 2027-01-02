// On-screen controls for touch devices: a floating stick, round buttons bound to input
// actions, free drags to look around, and taps for menus. Everything is drawn by code.
//
// Each frame: place the controls, update(input), then draw() after Renderer::present().
#pragma once

#include <map>
#include <string>
#include <vector>

#include "eng/input.hpp"

namespace eng {

// Margins of the screen hidden by rounded corners, the camera or the home bar, in pixels.
struct Insets {
  float left = 0, top = 0, right = 0, bottom = 0;
};
Insets safeArea();
// Pixels per interface point (3 on most iPhones, 1 on a desktop).
float pointScale();

class TouchControls {
 public:
  struct Look {
    bool visible = true;
    bool lit = false;  // the action makes sense right now
  };

  // Full deflection runs; a half push also holds `walk`.
  void setStick(int up, int down, int left, int right, int walk);
  void addButton(int action, const std::string& label);
  // Positions and radii are in screen pixels. Call when the screen size may have changed.
  void placeStick(Vector2 centre, float radius);
  void placeButton(int action, Vector2 centre, float radius);
  void look(int action, Look l);

  // Hidden controls let every touch through as a tap or a drag.
  void setActive(bool on);
  bool active() const { return active_; }

  // Reads the touch screen (or the mouse, as one finger) and feeds the input.
  void update(Input& in, float dt);
  void draw(float textScale) const;

  bool touched() const { return !tracked_.empty(); }
  // A short touch outside the controls since the last call.
  bool takeTap(Vector2* at);
  Vector2 buttonCentre(int action) const;
  Vector2 stickCentre() const { return stickAt_; }
  float stickRadius() const { return stickR_; }

  // Test scripts replace the fingers.
  void setVirtual(bool on) { virtual_ = on; }
  void setFinger(int id, Vector2 at) { fingers_[id] = at; }
  void liftFinger(int id) { fingers_.erase(id); }

 private:
  struct Button {
    int action;
    std::string label;
    Vector2 at{};
    float r = 0;
    Look look;
    bool held = false;
  };
  enum class Use { Stick, Button, Free };
  struct Finger {
    Use use = Use::Free;
    int button = -1;
    Vector2 start{}, last{};
    float travel = 0, age = 0;
  };
  std::map<int, Vector2> read() const;

  std::vector<Button> buttons_;
  std::map<int, Finger> tracked_;
  std::map<int, Vector2> fingers_;
  int up_ = -1, down_ = -1, left_ = -1, right_ = -1, walk_ = -1;
  Vector2 stickAt_{}, stick_{}, tap_{};
  float stickR_ = 0;
  bool active_ = false, virtual_ = false, tapped_ = false;
};

}  // namespace eng
