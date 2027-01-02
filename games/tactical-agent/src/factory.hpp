#pragma once

#include "engine/engine.hpp"

#include <string>
#include <vector>

struct GuardSpawn {
  std::string id;
  Vector3 pos;
  float yaw = 0;
  std::vector<Vector3> waypoints;
};

struct Pickup {
  Vector3 pos;
  int kind = 0;  // 0 ammo, 1 ration, 2 suppressor
  bool taken = false;
};

struct FactoryLevel {
  static constexpr float CELL = 2.0f;
  int cols = 0;
  int rows = 0;
  float width = 0;
  float depth = 0;
  Vector3 spawn{};
  Vector3 bomb{};
  std::vector<std::string> map;
  std::vector<eng::AABB> walls;
  std::vector<eng::AABB> solids;
  std::vector<eng::AABB> losBlockers;
  std::vector<eng::AABB> platforms;
  std::vector<eng::AABB> ceilings;
  std::vector<eng::AABB> crawlZones;
  std::vector<Pickup> pickups;
  std::vector<GuardSpawn> guards;
  std::vector<Vector3> crates;
  std::vector<Vector3> machines;
  std::vector<Vector3> tanks;
  std::vector<Vector3> catwalks;
  std::vector<Vector3> stairs;
  std::vector<Vector3> vents;
  std::vector<Vector3> conveyors;
  std::vector<Vector3> grates;
  std::vector<Vector3> rails;
  eng::NavGrid nav;

  char at(int c, int r) const;
  bool isMetal(float x, float z) const;
  bool inCrawl(float x, float z) const;
};

FactoryLevel buildFactory();
Vector3 cellCenter(int c, int r);
