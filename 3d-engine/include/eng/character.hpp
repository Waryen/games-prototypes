// Low-poly segmented humanoids (one rigid mesh per bone, as on the PSX) with fully
// procedural animation: poses are functions of time blended by exponential smoothing.
#pragma once

#include <array>

#include "eng/renderer.hpp"
#include "eng/texture.hpp"

namespace eng {

enum Bone {
  BonePelvis, BoneChest, BoneHead,
  BoneUpperArmL, BoneForearmL, BoneUpperArmR, BoneForearmR,
  BoneThighL, BoneShinL, BoneFootL, BoneThighR, BoneShinR, BoneFootR,
  BoneCount
};

struct Pose {
  std::array<Vector3, BoneCount> rot{};  // degrees: x = pitch, y = yaw, z = roll
  Vector3 offset{};                      // pelvis offset in character space
  float weaponAim = 0;                   // 0 = carried, 1 = shouldered / pointed
};

enum class Anim {
  Idle, Walk, Run, Crouch, Crawl, CrawlIdle, WallIdle, WallMove, Knock, Use, Choke, Choked, Surprised, Death, DeathFront
};
enum class Hold { None, Pistol, Rifle };

struct AnimInput {
  Anim anim = Anim::Idle;
  Hold hold = Hold::None;
  bool aiming = false;
  float aimPitch = 0;    // radians, positive looks up
  float headYaw = 0;     // radians
  float headPitch = 0;
  float speed = 0;       // m/s, drives the stride
  float side = 1;        // wall animations: direction of movement / peeking
};

enum class Headgear { None, Bandana, Balaclava, Beret, Helmet };
struct HumanoidLook {
  Color suit{52, 60, 70, 255};
  Color suitDark{34, 40, 48, 255};
  Color camo{0, 0, 0, 0};         // alpha 0 = plain suit
  Color vest{36, 40, 42, 255};
  Color skin{196, 152, 120, 255};
  Color hair{44, 34, 26, 255};
  Color accent{90, 96, 100, 255}; // headgear, straps
  Color boots{24, 24, 26, 255};
  Color gloves{28, 28, 30, 255};
  Headgear headgear = Headgear::None;
  bool goggles = false;
  bool pouches = true;
  float bulk = 1.0f;
};

class CharacterModel {
 public:
  void build(const HumanoidLook& look);
  void unload();
  const Mesh& bone(int i) const { return meshes_[i]; }
  const Mesh& pistol() const { return pistol_; }
  const Mesh& suppressor() const { return suppressor_; }
  const Mesh& rifle() const { return rifle_; }
  Texture2D texture() const { return tex_; }
  const HumanoidLook& look() const { return look_; }

 private:
  HumanoidLook look_;
  Mesh meshes_[BoneCount]{}, pistol_{}, suppressor_{}, rifle_{};
  Texture2D tex_{};
};

class Animator {
 public:
  void reset();
  void update(const AnimInput& in, float dt);
  // Short additive reactions.
  void hit() { hit_ = 1; }
  void recoil() { recoil_ = 1; }
  // Computes bone matrices for a character standing at `feet`.
  void solve(Vector3 feet, float yaw);
  const Matrix& matrix(int bone) const { return world_[bone]; }
  Vector3 headPos() const { return Vector3Transform({0, 0.2f, 0.05f}, world_[BoneHead]); }
  Vector3 muzzle(Hold h) const;
  Matrix weaponMatrix(Hold h) const;
  // True on the frames where a foot touches the ground.
  bool stepped() const { return stepped_; }
  void draw(Renderer& r, const CharacterModel& m, Hold hold, bool suppressor, const DrawParams& p, bool hideHead = false) const;

 private:
  Pose evaluate(const AnimInput& in) const;
  Pose pose_{};
  AnimInput in_{};
  std::array<Matrix, BoneCount> world_{};
  Vector3 tail_[2][3]{};  // bandana tails (verlet-like lag)
  Vector3 tailPrev_{};
  float phase_ = 0, time_ = 0, animTime_ = 0, hit_ = 0, recoil_ = 0;
  bool stepped_ = false, fresh_ = true;
};

}  // namespace eng
