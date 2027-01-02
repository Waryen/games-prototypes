// Small math helpers on top of raymath (which provides the Vector operators).
#pragma once

#include <cmath>
#include <cstdint>

#include "raylib.h"
#include "raymath.h"

namespace eng {

constexpr float kPi = 3.14159265358979f;
constexpr float kTau = kPi * 2.0f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float e0, float e1, float v) {
  float t = saturate((v - e0) / (e1 - e0));
  return t * t * (3.0f - 2.0f * t);
}
inline float wrapAngle(float a) {
  while (a > kPi) a -= kTau;
  while (a < -kPi) a += kTau;
  return a;
}
// Frame-rate independent exponential approach factor.
inline float damp(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }
inline float approach(float v, float target, float step) {
  return v < target ? std::fmin(v + step, target) : std::fmax(v - step, target);
}
inline float turnTowards(float yaw, float target, float maxStep) {
  float d = wrapAngle(target - yaw);
  return wrapAngle(yaw + clampf(d, -maxStep, maxStep));
}
inline Vector3 mix3(Vector3 a, Vector3 b, float t) {
  return {mixf(a.x, b.x, t), mixf(a.y, b.y, t), mixf(a.z, b.z, t)};
}
inline float distXZ(Vector3 a, Vector3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

// Yaw 0 looks along +Z, positive yaw turns towards +X.
inline float yawOf(float x, float z) { return std::atan2(x, z); }
inline float yawTo(Vector3 from, Vector3 to) { return yawOf(to.x - from.x, to.z - from.z); }
inline Vector3 yawDir(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

inline Color mulColor(Color c, float k) {
  auto f = [&](unsigned char v) { return (unsigned char)clampf(v * k, 0, 255); };
  return {f(c.r), f(c.g), f(c.b), c.a};
}
inline Color mixColor(Color a, Color b, float t) {
  auto f = [&](unsigned char x, unsigned char y) { return (unsigned char)clampf(mixf(x, y, t), 0, 255); };
  return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b), f(a.a, b.a)};
}
inline Color withAlpha(Color c, float a) {
  c.a = (unsigned char)clampf(a * 255.0f, 0, 255);
  return c;
}

// Deterministic generator: the simulation must replay identically in tests.
class Rng {
 public:
  explicit Rng(uint32_t seed = 1) : s_(seed ? seed : 1) {}
  uint32_t next() {
    s_ ^= s_ << 13;
    s_ ^= s_ >> 17;
    s_ ^= s_ << 5;
    return s_;
  }
  float unit() { return (next() & 0xFFFFFF) / 16777216.0f; }
  float range(float a, float b) { return a + (b - a) * unit(); }
  int below(int n) { return n > 0 ? (int)(next() % (uint32_t)n) : 0; }

 private:
  uint32_t s_;
};

}  // namespace eng
