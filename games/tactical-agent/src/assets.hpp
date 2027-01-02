// Every texture of the game, painted at start-up.
#pragma once

#include <string>

#include "eng/engine.hpp"

struct WallStyle {
  Texture2D low{}, high{};
};

struct Assets {
  // floors and ceilings
  Texture2D slab, plate, tile, grate, hazard, mark, ceiling, duct, cap;
  // walls: a 1.25 m skirting texture and an upper one
  WallStyle concrete, panel, industrial, clean, brick;
  // props
  Texture2D container, crate, barrel, metal, pipe, machine, console, screen, monitors, rack, locker, desk, belt, door, vault,
      goods, vending, lamp, wood, yellow, gate, cardboard, tank, gauge;
  // effects
  Texture2D glow, smoke, flash, blob, spark, noise;

  void build();
  void unload();
  WallStyle wall(const std::string& name) const;
  Texture2D floor(const std::string& name) const;
  // Painted sign with worn edges. Cached by the caller.
  static eng::Canvas sign(const std::string& text, Color bg, Color fg);
};
