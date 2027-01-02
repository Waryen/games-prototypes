// Minimal scene graph (flat list of entities) and fixed time-step loop.
#pragma once

#include <deque>
#include <functional>
#include <string>

#include "eng/renderer.hpp"

namespace eng {

struct Entity {
  std::string name;
  Mesh mesh{};
  Texture2D tex{};
  Vector3 pos{};
  float yaw = 0;
  Vector3 scale{1, 1, 1};
  DrawParams params{};
  bool visible = true;
  bool lowCameraOnly = false;  // ceilings, hanging props: skipped when the camera is above them
  float cullRadius = 0;        // 0 = never culled
  Vector3 cullCenter{};        // relative to pos
  // Optional per-step behaviour (animated machines, fans...).
  std::function<void(Entity&, float dt, float time)> update;
  Matrix xform() const;
};

class Scene {
 public:
  Entity& add(Entity e);  // references stay valid (deque)
  Entity* find(const std::string& name);
  void clear() { items_.clear(); }
  void update(float dt);
  void draw(Renderer& r, const Camera3D& cam, float viewDistance) const;
  size_t size() const { return items_.size(); }

 private:
  std::deque<Entity> items_;
  float time_ = 0;
};

class FixedLoop {
 public:
  explicit FixedLoop(float hz = 60.0f) : step_(1.0f / hz) {}
  // Runs `fn(step)` as many times as needed; drops time after a long stall.
  template <typename Fn>
  void advance(float frameDt, Fn&& fn) {
    acc_ += std::fmin(frameDt, 0.1f);
    while (acc_ >= step_) {
      fn(step_);
      acc_ -= step_;
    }
  }
  float step() const { return step_; }

 private:
  float step_, acc_ = 0;
};

}  // namespace eng
