// The factory: parses the level file, builds collision, navigation, static geometry with
// baked lighting, and runs the machinery (doors, belts, presses, fans, steam).
#pragma once

#include <string>
#include <vector>

#include "assets.hpp"
#include "eng/engine.hpp"

enum SurfaceMaterial { SurfConcrete = 0, SurfMetal = 1 };
constexpr float kDeckY = 2.8f;      // upper level
constexpr float kVentHeight = 0.72f;

struct Waypoint {
  Vector3 pos{};
  float wait = 0;
  float yaw = 0;
  bool hasYaw = false;
};
struct GuardSpawn {
  std::string name;
  Vector3 pos{};
  float yaw = 0;
  std::vector<Waypoint> route;
};
struct CameraSpawn {
  std::string name;
  Vector3 pos{};
  float yaw = 0, sweep = 0.6f;
};
enum class ItemType { Ammo, Ration, Suppressor, Card, Box };
struct ItemSpawn {
  ItemType type;
  Vector3 pos{};
};
struct Checkpoint {
  std::string room;
  Vector3 pos{};
  float yaw = 0;
};
struct Door {
  std::string name;
  Vector3 pos{};
  bool alongX = true;  // leaves slide along X
  float width = 2;
  float open = 0;
  float hold = 0;
  bool locked = false;
  int solid = -1;
  eng::Entity* leaf[2] = {};
};
struct RoomStyle {
  std::string label;
  float height = 3.6f, pitch = 56, dist = 11.5f;
  Vector3 ambient{.2f, .25f, .28f};
};
struct Press {
  Vector3 pos{};
  float phase = 0, head = 0;
  eng::Entity* ram = nullptr;
};
struct WorldEvent {
  enum Type { DoorMove, DoorDenied, PressSlam } type;
  Vector3 pos;
};

class World {
 public:
  // Returns false and fills `error` when the level text is invalid.
  bool load(const std::string& text, const Assets& assets, std::string& error);
  void unload();
  void resetDynamic();

  struct Presence {
    Vector3 pos;
    bool opensLocked;
  };
  void update(float dt, const std::vector<Presence>& actors);
  void draw(eng::Renderer& r, const Camera3D& cam, float time);

  int roomAt(Vector3 p) const { return file.roomAt((int)p.x, (int)p.z); }
  const RoomStyle& style(int room) const { return styles[room < 0 ? 0 : room]; }
  bool inVent(Vector3 p) const;
  Door* nearestDoor(Vector3 p, float maxDist);
  const Assets& assets() const { return *a_; }

  eng::LevelFile file;
  eng::CollisionWorld col;
  eng::NavGrid nav;
  eng::Scene scene;
  std::vector<eng::PointLight> lights;
  std::vector<RoomStyle> styles;
  std::vector<GuardSpawn> guards;
  std::vector<CameraSpawn> cameras;
  std::vector<ItemSpawn> items;
  std::vector<Checkpoint> checkpoints;
  std::vector<Vector3> reinforcements;
  std::vector<Door> doors;
  std::vector<Press> presses;
  std::vector<WorldEvent> events;  // drained by the game every step
  Vector3 playerStart{};
  float playerYaw = 0;
  Vector3 bomb{};
  Texture2D radar{};  // kRadarScale pixels per metre
  static constexpr int kRadarScale = 3;

 private:
  struct Steam {
    Vector3 pos;
    float yaw;
  };
  struct Belt {
    float x0, x1, z;
    float dir;
  };
  const Assets* a_ = nullptr;
  std::vector<Steam> steam_;
  std::vector<Belt> belts_;
  std::vector<Vector3> lamps_;
  std::vector<Texture2D> ownTex_;
  Mesh beltItem_{};
  int ventRoom_ = -2;
  float time_ = 0;
};
