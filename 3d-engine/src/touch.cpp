#include "eng/touch.hpp"

#include <algorithm>

#include "eng/text.hpp"

#if defined(ENG_PLATFORM_IOS)
extern "C" void iosSafeArea(float ltrb[4]);
#endif

namespace eng {
namespace {
constexpr float kDead = 0.22f;     // stick deflection ignored
constexpr float kRunFrom = 0.72f;  // below: walk without noise
constexpr float kTapTime = 0.6f;

float dist(Vector2 a, Vector2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
void octagon(Vector2 c, float r, Color fill, Color edge, float line) {
  DrawPoly(c, 8, r, 22.5f, fill);
  DrawPolyLinesEx(c, 8, r, 22.5f, line, edge);
}
}  // namespace

Insets safeArea() {
#if defined(ENG_PLATFORM_IOS)
  float v[4] = {};
  iosSafeArea(v);
  return {v[0], v[1], v[2], v[3]};
#else
  return {};
#endif
}

float pointScale() {
#if defined(ENG_PLATFORM_IOS)
  return GetWindowScaleDPI().x;
#else
  return 1.0f;
#endif
}

void TouchControls::setStick(int up, int down, int left, int right, int walk) {
  up_ = up, down_ = down, left_ = left, right_ = right, walk_ = walk;
}

void TouchControls::addButton(int action, const std::string& label) {
  Button b;
  b.action = action;
  b.label = label;
  buttons_.push_back(b);
}

void TouchControls::placeStick(Vector2 c, float r) {
  stickAt_ = c;
  stickR_ = r;
}

void TouchControls::placeButton(int action, Vector2 c, float r) {
  for (Button& b : buttons_)
    if (b.action == action) b.at = c, b.r = r;
}

void TouchControls::look(int action, Look l) {
  for (Button& b : buttons_)
    if (b.action == action) b.look = l;
}

Vector2 TouchControls::buttonCentre(int action) const {
  for (const Button& b : buttons_)
    if (b.action == action) return b.at;
  return {-1, -1};
}

void TouchControls::setActive(bool on) {
  if (active_ == on) return;
  active_ = on;
  // A finger already down neither presses a control that appears under it nor taps.
  for (auto& [id, f] : tracked_) {
    f.use = Use::Free;
    f.age = kTapTime;
  }
}

std::map<int, Vector2> TouchControls::read() const {
  if (virtual_) return fingers_;
  std::map<int, Vector2> m;
  for (int i = 0; i < GetTouchPointCount(); i++) m[GetTouchPointId(i)] = GetTouchPosition(i);
  if (m.empty() && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) m[-1] = GetMousePosition();
  return m;
}

void TouchControls::update(Input& in) {
  const std::map<int, Vector2> now = read();
  const float pt = pointScale();

  for (auto it = tracked_.begin(); it != tracked_.end();) {
    const Finger& f = it->second;
    if (now.count(it->first)) {
      ++it;
      continue;
    }
    if (f.use == Use::Free && f.age < kTapTime && f.travel < 14 * pt) {
      tap_ = f.start;
      tapped_ = true;
    }
    it = tracked_.erase(it);
  }

  for (const auto& [id, p] : now) {
    auto it = tracked_.find(id);
    if (it == tracked_.end()) {
      Finger f;
      f.start = f.last = p;
      if (active_) {
        float best = 1.0f;  // the closest button, with a margin for the thumb
        for (size_t i = 0; i < buttons_.size(); i++) {
          const Button& b = buttons_[i];
          float d = dist(p, b.at) / (b.r + 9 * pt);
          if (b.look.visible && d < best) best = d, f.use = Use::Button, f.button = (int)i;
        }
        if (f.use == Use::Free && dist(p, stickAt_) < stickR_ * 1.5f) f.use = Use::Stick;
      }
      it = tracked_.emplace(id, f).first;
    }
    Finger& f = it->second;
    f.travel += dist(p, f.last);
    f.age += GetFrameTime();
    if (active_ && f.use == Use::Free) in.addLook({(p.x - f.last.x) / pt * 0.0065f, (p.y - f.last.y) / pt * 0.0055f});
    f.last = p;
  }

  // --- results
  stick_ = {};
  for (Button& b : buttons_) b.held = false;
  if (active_)
    for (const auto& [id, f] : tracked_) {
      if (f.use == Use::Button && buttons_[f.button].look.visible) buttons_[f.button].held = true;
      if (f.use == Use::Stick && stickR_ > 0) {
        stick_ = {(f.last.x - stickAt_.x) / stickR_, (f.last.y - stickAt_.y) / stickR_};
        float l = std::hypot(stick_.x, stick_.y);
        if (l > 1) stick_ = {stick_.x / l, stick_.y / l};
      }
    }
  for (const Button& b : buttons_) in.setTouch(b.action, b.held);
  float l = std::hypot(stick_.x, stick_.y);
  in.setTouchStick(l > kDead ? Vector2{stick_.x / l, stick_.y / l} : Vector2{0, 0});
  in.setTouch(walk_, l > kDead && l < kRunFrom);
}

bool TouchControls::takeTap(Vector2* at) {
  if (!tapped_) return false;
  tapped_ = false;
  *at = tap_;
  return true;
}

void TouchControls::draw(float textScale) const {
  if (!active_) return;
  const float pt = pointScale(), line = std::max(1.0f, 1.5f * pt);
  const Color fill{4, 22, 18, 120}, edge{96, 190, 140, 150}, on{60, 170, 120, 190}, lit{240, 184, 60, 230};

  octagon(stickAt_, stickR_, fill, edge, line);
  octagon(stickAt_, stickR_ * kRunFrom, {0, 0, 0, 0}, {96, 190, 140, 60}, line);
  float l = std::hypot(stick_.x, stick_.y);
  Vector2 knob{stickAt_.x + stick_.x * stickR_ * 0.72f, stickAt_.y + stick_.y * stickR_ * 0.72f};
  octagon(knob, stickR_ * 0.4f, l > kDead ? on : Color{40, 96, 76, 170}, edge, line);

  const int scale = std::max(1, (int)std::lround(textScale));
  for (const Button& b : buttons_) {
    if (!b.look.visible || b.r <= 0) continue;
    octagon(b.at, b.r, b.held ? on : fill, b.look.lit ? lit : edge, b.look.lit ? line * 1.6f : line);
    drawTextCentered(b.label, b.at.x, b.at.y - kFontHeight * scale * 0.5f, b.look.lit ? Color{255, 226, 150, 255} : Color{214, 236, 222, 220}, scale);
  }
}

}  // namespace eng
