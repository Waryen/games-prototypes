// Codec portraits: small heads sculpted with signed distance functions, ray-marched once
// at start-up and inked in the green palette of a codec screen.
#pragma once

#include "eng/engine.hpp"

enum class Face { Agent, Commander, Operator, Count };

class Portraits {
 public:
  static constexpr int W = 60, H = 84;
  void build();
  void unload();
  // mouth: 0 closed, 1 half, 2 open.
  void draw(Face f, float x, float y, int mouth, bool blink, Color tint) const;

 private:
  Texture2D sheet_{};  // columns: mouth 0-2, blink; rows: faces
};
