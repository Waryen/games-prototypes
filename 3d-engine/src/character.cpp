#include "eng/character.hpp"

#include <algorithm>

namespace eng {
namespace {

constexpr float kThigh = 0.44f, kShin = 0.42f, kAnkle = 0.085f;
constexpr float kChestY = 0.10f, kNeckY = 0.47f;
constexpr float kShoulderX = 0.205f, kShoulderY = 0.40f, kUpperArm = 0.285f;
constexpr float kHipX = 0.095f;
constexpr float kHeadScale = 1.13f;

// Texture atlas regions (128x128).
constexpr float A = 1.0f / 128.0f;
constexpr UvRect kFaceUv{0 * A, 0 * A, 64 * A, 40 * A};
constexpr UvRect kTorsoUv{0 * A, 64 * A, 64 * A, 128 * A};
constexpr UvRect kArmUv{64 * A, 64 * A, 96 * A, 128 * A};
constexpr UvRect kLegUv{96 * A, 64 * A, 128 * A, 128 * A};
constexpr UvRect kBootUv{0 * A, 42 * A, 30 * A, 62 * A};
constexpr UvRect kGearUv{32 * A, 42 * A, 62 * A, 62 * A};
constexpr UvRect kMetalUv{66 * A, 2 * A, 94 * A, 30 * A};
constexpr UvRect kGloveUv{66 * A, 34 * A, 94 * A, 62 * A};
constexpr UvRect kClothUv{98 * A, 2 * A, 126 * A, 30 * A};

Matrix boneRot(Vector3 deg) {
  Matrix z = MatrixRotateZ(deg.z * DEG2RAD), x = MatrixRotateX(deg.x * DEG2RAD), y = MatrixRotateY(deg.y * DEG2RAD);
  return MatrixMultiply(MatrixMultiply(z, x), y);
}
Matrix at(float x, float y, float z) { return MatrixTranslate(x, y, z); }

Canvas paintAtlas(const HumanoidLook& k) {
  Canvas c(128, 128, k.suit);
  auto cloth = [&](int x0, int y0, int w, int h, Color base, bool camo) {
    Canvas t(w, h, base);
    if (camo && k.camo.a) {
      t.shade([&](int x, int y, Color o) {
        float n = tileFbm((float)x / w, (float)y / h, 5, 2, 77);
        float m = tileFbm((float)x / w, (float)y / h, 6, 2, 31);
        return n > 0.56f ? k.camo : m > 0.58f ? k.suitDark : o;
      });
    }
    t.shade([&](int x, int y, Color o) {  // folds
      float n = tileFbm((float)x / w, (float)y / h * 2.0f, 4, 3, 5);
      return mulColor(o, 0.72f + 0.56f * n);
    });
    t.noise(0.05f, 9);
    c.blit(t, x0, y0);
  };
  cloth(0, 64, 64, 64, k.suit, true);
  cloth(64, 64, 32, 64, k.suit, true);
  cloth(96, 64, 32, 64, k.suit, true);

  // --- torso: vest with straps, zip, chest rig. Centre of the region is the front.
  {
    Color v = k.vest, hi = mulColor(v, 1.45f), lo = mulColor(v, 0.55f);
    for (int y = 70; y < 118; y++)
      for (int x = 2; x < 62; x++) {
        bool armhole = (x > 12 && x < 20) || (x > 44 && x < 52);
        if (armhole && y < 92) continue;
        float n = tileFbm(x / 64.0f, y / 64.0f, 8, 2, 3);
        c.at(x, y) = mulColor(v, 0.8f + 0.4f * n);
      }
    c.rect(31, 70, 2, 48, lo);
    c.rect(33, 70, 1, 48, hi);
    for (int s : {23, 39}) {
      c.rect(s, 64, 3, 40, k.accent);
      c.rect(s + 2, 64, 1, 40, mulColor(k.accent, 0.6f));
    }
    c.rect(2, 104, 60, 2, lo);
    for (int x : {20, 27, 35, 42}) {
      c.rect(x, 94, 6, 9, mulColor(v, 1.15f));
      c.frame(x, 94, 6, 9, hi, lo);
    }
    c.rect(0, 118, 64, 5, {26, 24, 22, 255});  // belt
    c.rect(30, 118, 5, 5, {150, 146, 130, 255});
    c.rect(0, 84, 10, 20, mulColor(v, 1.1f));  // back pack straps
    c.rect(54, 84, 10, 20, mulColor(v, 1.1f));
  }
  // --- arms: shoulder patch, elbow pad, glove cuff
  c.rect(64, 96, 32, 7, mulColor(k.suitDark, 0.8f));
  c.rect(64, 96, 32, 1, mulColor(k.suit, 1.3f));
  c.rect(64, 120, 32, 8, k.gloves);
  c.rect(64, 119, 32, 1, mulColor(k.gloves, 1.9f));
  c.rect(76, 70, 7, 6, k.accent);
  // --- legs: knee pad, thigh pocket
  c.rect(104, 92, 16, 9, k.suitDark);
  c.frame(104, 92, 16, 9, mulColor(k.suit, 1.5f), mulColor(k.suitDark, 0.5f));
  c.rect(98, 74, 8, 11, mulColor(k.suit, 0.85f));
  c.frame(98, 74, 8, 11, mulColor(k.suit, 1.25f), mulColor(k.suit, 0.5f));
  c.rect(96, 121, 32, 7, k.boots);

  // --- head: 64x40, front centred on x = 32, chin at the bottom
  {
    Color s = k.skin, sh = mulColor(s, 0.68f), dk = mulColor(s, 0.42f), hi = mulColor(s, 1.16f);
    c.rect(0, 0, 64, 40, s);
    c.shade([&](int x, int y, Color o) {
      if (x >= 64 || y >= 40) return o;
      float side = std::fabs(x - 32.0f) / 32.0f;
      return mulColor(o, 1.08f - 0.45f * side * side - 0.10f * hash2(x, y, 4));
    });
    bool masked = k.headgear == Headgear::Balaclava;
    Color hair = k.hair;
    if (!masked) {
      c.rect(0, 0, 64, 9, hair);
      c.rect(0, 0, 19, 27, hair);
      c.rect(45, 0, 19, 27, hair);
      c.rect(0, 27, 12, 6, hair);
      c.rect(52, 27, 12, 6, hair);
      for (int x = 19; x < 45; x++)
        if (hash2(x, 1, 8) > 0.4f) c.rect(x, 9, 1, 1 + (int)(hash2(x, 2, 8) * 3), hair);
      c.shade([&](int x, int y, Color o) {  // strands
        if (x < 64 && y < 34 && o.r == hair.r && o.g == hair.g) return mulColor(o, 0.7f + 0.8f * hash2(x, y / 5, 21));
        return o;
      });
    }
    // brow shadow, eye sockets, nose, mouth: PSX faces are mostly shadows
    c.rect(22, 15, 8, 2, mulColor(hair, masked ? 0.8f : 0.9f));
    c.rect(34, 15, 8, 2, mulColor(hair, masked ? 0.8f : 0.9f));
    c.rect(22, 17, 8, 4, dk);
    c.rect(34, 17, 8, 4, dk);
    c.rect(24, 18, 4, 2, {206, 204, 196, 255});
    c.rect(36, 18, 4, 2, {206, 204, 196, 255});
    c.rect(26, 18, 2, 2, {30, 44, 60, 255});
    c.rect(36, 18, 2, 2, {30, 44, 60, 255});
    c.rect(31, 17, 2, 8, hi);
    c.rect(29, 24, 1, 2, sh);
    c.rect(34, 24, 1, 2, sh);
    c.rect(30, 26, 4, 1, dk);
    c.rect(27, 30, 10, 1, mulColor(s, 0.45f));
    c.rect(28, 31, 8, 1, mulColor(s, 0.85f));
    c.rect(22, 22, 4, 5, mulColor(s, 0.88f));
    c.rect(38, 22, 4, 5, mulColor(s, 0.88f));
    if (!masked) c.shade([&](int x, int y, Color o) {  // stubble
      if (x > 17 && x < 47 && y > 27 && y < 40 && ((x + y) & 1)) return mulColor(o, 0.78f);
      return o;
    });
    if (masked) {
      Color m = k.accent;
      for (int y = 0; y < 40; y++)
        for (int x = 0; x < 64; x++) {
          bool slit = y >= 14 && y <= 21 && x >= 20 && x <= 43;
          if (!slit) c.at(x, y) = mulColor(m, 0.75f + 0.5f * tileFbm(x / 64.0f, y / 40.0f, 9, 2, 6) - 0.3f * std::fabs(x - 32.0f) / 32.0f);
        }
      c.rect(28, 29, 8, 1, mulColor(m, 0.4f));
      c.rect(20, 13, 24, 1, mulColor(m, 0.4f));
      c.rect(20, 22, 24, 1, mulColor(m, 1.5f));
    }
    if (k.headgear == Headgear::Bandana) {
      c.rect(0, 8, 64, 6, k.accent);
      c.rect(0, 8, 64, 1, mulColor(k.accent, 1.35f));
      c.rect(0, 13, 64, 1, mulColor(k.accent, 0.5f));
      c.rect(0, 11, 64, 1, mulColor(k.accent, 0.8f));
    }
  }
  // --- small materials
  auto swatch = [&](int x, int y, Color col, float n, uint32_t seed) {
    Canvas t(32, 32, col);
    t.noise(n, seed).frame(0, 0, 32, 32, mulColor(col, 1.5f), mulColor(col, 0.5f));
    c.blit(t, x, y);
  };
  Canvas boot(32, 22, k.boots);
  boot.noise(0.15f, 3).rect(0, 17, 32, 5, mulColor(k.boots, 0.45f)).rect(0, 0, 32, 1, mulColor(k.boots, 1.9f));
  for (int y = 3; y < 15; y += 3) boot.rect(12, y, 8, 1, mulColor(k.boots, 2.2f));
  c.blit(boot, 0, 40);
  Canvas gear(32, 22, k.vest);
  gear.noise(0.1f, 4).frame(0, 0, 32, 22, mulColor(k.vest, 1.7f), mulColor(k.vest, 0.5f)).rect(0, 7, 32, 1, mulColor(k.vest, 0.5f));
  gear.rect(13, 5, 6, 5, mulColor(k.vest, 1.6f));
  c.blit(gear, 32, 40);
  swatch(64, 0, {62, 66, 74, 255}, 0.08f, 11);
  c.rect(68, 8, 20, 2, {120, 126, 138, 255});
  swatch(64, 32, k.gloves, 0.12f, 12);
  swatch(96, 0, k.accent, 0.10f, 13);
  swatch(96, 32, k.suitDark, 0.10f, 14);
  return c.quantize(48);
}

}  // namespace

void CharacterModel::build(const HumanoidLook& k) {
  look_ = k;
  tex_ = paintAtlas(k).upload(false);
  const float b = k.bulk;
  MeshBuilder m[BoneCount];

  m[BonePelvis].loft({{-0.12f, 0, 0, 0.13f * b, 0.10f * b}, {-0.02f, 0, 0, 0.165f * b, 0.118f * b}, {0.12f, 0, 0, 0.15f * b, 0.10f * b}},
                     8, {kTorsoUv.u0, 116 * A, kTorsoUv.u1, 127 * A});
  m[BoneChest].loft({{-0.02f, 0, 0, 0.148f * b, 0.10f * b},
                     {0.14f, 0, 0.005f, 0.172f * b, 0.118f * b},
                     {0.30f, 0, 0.008f, 0.208f * b, 0.13f * b},
                     {0.41f, 0, -0.004f, 0.185f * b, 0.112f * b},
                     {0.475f, 0, -0.01f, 0.085f, 0.075f}},
                    8, {kTorsoUv.u0, kTorsoUv.v0, kTorsoUv.u1, 118 * A});
  if (k.pouches) {
    for (float s : {-1.0f, 1.0f}) {
      m[BonePelvis].boxFit({s * 0.145f * b, 0.03f, -0.045f}, {0.075f, 0.11f, 0.09f}, kNeutral, FaceAll, kGearUv);
      m[BonePelvis].boxFit({s * 0.075f, 0.04f, 0.118f * b}, {0.075f, 0.09f, 0.045f}, kNeutral, FaceAll, kGearUv);
    }
    m[BoneChest].boxFit({0, 0.23f, -0.145f * b}, {0.20f, 0.26f, 0.09f}, kNeutral, FaceAll, kGearUv);
  }
  m[BoneThighR].boxFit({-0.10f * b, -0.14f, 0.0f}, {0.045f, 0.17f, 0.085f}, kNeutral, FaceAll, kGearUv);  // holster

  // head
  {
    MeshBuilder& h = m[BoneHead];
    h.loft({{-0.03f, 0, -0.012f, 0.056f, 0.056f}, {0.08f, 0, -0.008f, 0.054f, 0.056f}}, 6,
           {24 * A, 30 * A, 40 * A, 39 * A}, k.headgear == Headgear::Balaclava ? Color{110, 110, 110, 255} : Color{100, 100, 100, 255}, false);
    float s = kHeadScale;
    h.loft({{0.045f * s, 0, 0.022f, 0.044f * s, 0.052f * s},
            {0.085f * s, 0, 0.012f, 0.070f * s, 0.080f * s},
            {0.165f * s, 0, 0.004f, 0.086f * s, 0.100f * s},
            {0.235f * s, 0, 0.0f, 0.090f * s, 0.106f * s},
            {0.295f * s, 0, -0.004f, 0.076f * s, 0.090f * s},
            {0.325f * s, 0, -0.006f, 0.038f * s, 0.046f * s}},
           10, kFaceUv);
    // nose
    MeshBuilder n;
    n.boxFit({0, 0.158f * s, 0.108f * s}, {0.022f, 0.045f, 0.022f}, kNeutral, FaceAll, {30 * A, 20 * A, 34 * A, 25 * A});
    if (k.headgear != Headgear::Balaclava) h.append(n, MatrixIdentity());
    if (k.headgear == Headgear::Bandana)
      h.loft({{0.215f * s, 0, 0, 0.094f * s, 0.110f * s}, {0.255f * s, 0, 0, 0.092f * s, 0.108f * s}}, 10, kClothUv, kNeutral, false);
    if (k.headgear == Headgear::Helmet || k.headgear == Headgear::Beret) {
      bool beret = k.headgear == Headgear::Beret;
      float w = beret ? 0.118f : 0.112f;
      h.loft({{0.215f * s, 0, 0, w * s * 0.94f, 0.118f * s},
              {0.265f * s, beret ? 0.015f : 0, -0.005f, w * s, 0.122f * s},
              {0.32f * s, beret ? 0.02f : 0, -0.005f, w * s * 0.8f, 0.095f * s},
              {0.345f * s, beret ? 0.02f : 0, -0.005f, w * s * 0.35f, 0.045f * s}},
             10, kClothUv);
    }
    if (k.goggles) {
      h.boxFit({0, 0.262f * s, 0.098f * s}, {0.145f, 0.055f, 0.045f}, {90, 96, 104, 255}, FaceAll, kMetalUv);
      h.boxFit({-0.036f, 0.262f * s, 0.122f * s}, {0.052f, 0.038f, 0.02f}, {70, 150, 190, 255}, FaceAll, kMetalUv);
      h.boxFit({0.036f, 0.262f * s, 0.122f * s}, {0.052f, 0.038f, 0.02f}, {70, 150, 190, 255}, FaceAll, kMetalUv);
    }
  }

  const UvRect up{kArmUv.u0, kArmUv.v0, kArmUv.u1, 97 * A}, fo{kArmUv.u0, 97 * A, kArmUv.u1, 121 * A};
  for (int s = 0; s < 2; s++) {
    MeshBuilder& ua = m[s ? BoneUpperArmR : BoneUpperArmL];
    MeshBuilder& fa = m[s ? BoneForearmR : BoneForearmL];
    float ab = b * 0.98f;
    ua.loft({{-0.30f, 0, 0, 0.047f * ab, 0.047f * ab}, {-0.12f, 0, 0, 0.061f * ab, 0.063f * ab}, {-0.01f, 0, 0, 0.066f * ab, 0.070f * ab},
             {0.045f, 0, 0, 0.040f * ab, 0.045f * ab}}, 6, up);
    fa.loft({{-0.245f, 0, 0, 0.035f, 0.037f}, {-0.09f, 0, 0, 0.050f * ab, 0.050f * ab}, {0.02f, 0, 0, 0.046f * ab, 0.046f * ab}}, 6, fo);
    fa.boxFit({0, -0.295f, 0.004f}, {0.052f, 0.115f, 0.075f}, kNeutral, FaceAll, kGloveUv);
    fa.boxFit({0, -0.27f, 0.045f}, {0.030f, 0.055f, 0.03f}, kNeutral, FaceAll, kGloveUv);
  }
  const UvRect th{kLegUv.u0, kLegUv.v0, kLegUv.u1, 95 * A}, sh{kLegUv.u0, 92 * A, kLegUv.u1, 127 * A};
  for (int s = 0; s < 2; s++) {
    MeshBuilder& t = m[s ? BoneThighR : BoneThighL];
    MeshBuilder& k2 = m[s ? BoneShinR : BoneShinL];
    MeshBuilder& f = m[s ? BoneFootR : BoneFootL];
    t.loft({{-kThigh - 0.01f, 0, 0, 0.060f * b, 0.064f * b}, {-0.20f, 0, 0, 0.083f * b, 0.090f * b}, {0.05f, 0, 0, 0.088f * b, 0.096f * b}}, 7, th);
    k2.loft({{-kShin + 0.01f, 0, 0, 0.046f * b, 0.050f * b}, {-0.14f, 0, -0.012f, 0.063f * b, 0.070f * b}, {0.03f, 0, 0, 0.060f * b, 0.064f * b}}, 7, sh);
    f.boxFit({0, -0.030f, -0.005f}, {0.098f, 0.115f, 0.125f}, kNeutral, FaceAll, kBootUv);
    f.boxFit({0, -0.052f, 0.105f}, {0.092f, 0.066f, 0.13f}, kNeutral, FaceAll, kBootUv);
  }
  for (int i = 0; i < BoneCount; i++) meshes_[i] = m[i].upload();

  // Weapons: barrel along +Z, origin at the grip.
  MeshBuilder p;
  p.boxFit({0, 0.035f, 0.065f}, {0.030f, 0.042f, 0.20f}, kNeutral, FaceAll, kMetalUv);
  p.boxFit({0, 0.008f, 0.075f}, {0.026f, 0.025f, 0.13f}, {90, 90, 90, 255}, FaceAll, kMetalUv);
  p.boxFit({0, -0.035f, -0.005f}, {0.028f, 0.095f, 0.045f}, {80, 80, 80, 255}, FaceAll, kMetalUv);
  pistol_ = p.upload();
  MeshBuilder sp;
  sp.boxFit({0, 0.035f, 0.245f}, {0.032f, 0.032f, 0.17f}, {70, 70, 74, 255}, FaceAll, kMetalUv);
  suppressor_ = sp.upload();
  MeshBuilder r;
  r.boxFit({0, 0.03f, 0.10f}, {0.042f, 0.075f, 0.34f}, kNeutral, FaceAll, kMetalUv);
  r.boxFit({0, 0.02f, -0.20f}, {0.036f, 0.095f, 0.28f}, {86, 88, 92, 255}, FaceAll, kMetalUv);
  r.boxFit({0, 0.035f, 0.39f}, {0.022f, 0.022f, 0.26f}, {110, 110, 116, 255}, FaceAll, kMetalUv);
  r.boxFit({0, -0.065f, 0.11f}, {0.030f, 0.14f, 0.055f}, {84, 84, 84, 255}, FaceAll, kMetalUv);
  r.boxFit({0, -0.045f, -0.03f}, {0.030f, 0.09f, 0.04f}, {84, 84, 84, 255}, FaceAll, kMetalUv);
  r.boxFit({0, 0.095f, 0.06f}, {0.020f, 0.028f, 0.20f}, {100, 100, 104, 255}, FaceAll, kMetalUv);
  rifle_ = r.upload();
}

void CharacterModel::unload() {
  for (Mesh& m : meshes_) UnloadMesh(m);
  UnloadMesh(pistol_);
  UnloadMesh(suppressor_);
  UnloadMesh(rifle_);
  UnloadTexture(tex_);
}

void Animator::reset() {
  *this = Animator{};
}

Pose Animator::evaluate(const AnimInput& in) const {
  Pose p;
  auto& R = p.rot;
  float s = std::sin(phase_), c = std::cos(phase_), t = time_;
  auto stride = [&](float hip, float knee, float kneeBase, float hipBase) {
    R[BoneThighL] = {hipBase - hip * s, 0, 3};
    R[BoneThighR] = {hipBase + hip * s, 0, -3};
    float kl = kneeBase + knee * std::max(0.0f, c), kr = kneeBase + knee * std::max(0.0f, -c);
    R[BoneShinL] = {kl, 0, 0};
    R[BoneShinR] = {kr, 0, 0};
    R[BoneFootL] = {-(R[BoneThighL].x + kl) * 0.6f, 0, 0};
    R[BoneFootR] = {-(R[BoneThighR].x + kr) * 0.6f, 0, 0};
  };
  auto rifleCarry = [&](float sway) {
    R[BoneUpperArmR] = {18 + sway, 0, -16};
    R[BoneForearmR] = {-88, 38, 0};
    R[BoneUpperArmL] = {-28 + sway, 0, 12};
    R[BoneForearmL] = {-72, -48, 0};
  };
  auto kneel = [&]() {
    R[BoneThighL] = {-88, 12, 0};
    R[BoneShinL] = {92, 0, 0};
    R[BoneFootL] = {-4, 0, 0};
    R[BoneThighR] = {6, -10, 0};
    R[BoneShinR] = {96, 0, 0};
    R[BoneFootR] = {-40, 0, 0};
  };

  switch (in.anim) {
    case Anim::Idle: {
      float b = std::sin(t * 1.7f);
      R[BoneChest] = {4 + b * 1.2f, 0, 0};
      R[BoneUpperArmL] = {6 + b, 0, 11};
      R[BoneUpperArmR] = {6 + b, 0, -11};
      R[BoneForearmL] = {-22, 0, 0};
      R[BoneForearmR] = {-22, 0, 0};
      R[BoneThighL] = {-5, 8, 6};
      R[BoneThighR] = {1, -8, -6};
      R[BoneShinL] = {8, 0, 0};
      R[BoneShinR] = {6, 0, 0};
      R[BoneFootL] = {-3, 0, -6};
      R[BoneFootR] = {-7, 0, 6};
      if (in.hold == Hold::Rifle) rifleCarry(b);
      break;
    }
    case Anim::Walk: {
      bool rifle = in.hold == Hold::Rifle;
      // The agent sneaks with bent knees, guards stroll.
      if (rifle) stride(26, 34, 6, -2);
      else stride(24, 34, 26, -20);
      R[BonePelvis] = {0, -6 * s, 0};
      R[BoneChest] = {rifle ? 4.0f : 17.0f, 11 * s, 0};
      R[BoneHead] = {rifle ? 0.0f : -12.0f, -5 * s, 0};
      R[BoneUpperArmL] = {18 * s - 6, 0, 10};
      R[BoneUpperArmR] = {-18 * s - 6, 0, -10};
      R[BoneForearmL] = {-42, 0, 0};
      R[BoneForearmR] = {-42, 0, 0};
      if (rifle) rifleCarry(4 * s);
      break;
    }
    case Anim::Run: {
      stride(46, 88, 14, -12);
      R[BonePelvis] = {6, -10 * s, 0};
      R[BoneChest] = {16, 20 * s, 0};
      R[BoneHead] = {-16, -9 * s, 0};
      R[BoneUpperArmL] = {46 * s + 4, 0, 12};
      R[BoneUpperArmR] = {-46 * s + 4, 0, -12};
      R[BoneForearmL] = {-88 + 14 * s, 0, 0};
      R[BoneForearmR] = {-88 - 14 * s, 0, 0};
      if (in.hold == Hold::Rifle) rifleCarry(10 * s);
      break;
    }
    case Anim::Crouch: {
      float b = std::sin(t * 1.7f);
      kneel();
      R[BoneChest] = {18 + b, 0, 0};
      R[BoneHead] = {-10, 0, 0};
      R[BoneUpperArmL] = {-34, 0, 8};
      R[BoneForearmL] = {-58, -18, 0};
      R[BoneUpperArmR] = {-6, 0, -14};
      R[BoneForearmR] = {-48, 10, 0};
      if (in.hold == Hold::Rifle) rifleCarry(b);
      break;
    }
    case Anim::Crawl:
    case Anim::CrawlIdle: {
      float k = in.anim == Anim::Crawl ? 1.0f : 0.0f;
      R[BonePelvis] = {86, 5 * s * k, 0};
      R[BoneChest] = {-10, 7 * s * k, 0};
      R[BoneHead] = {-48, 0, 0};
      R[BoneUpperArmL] = {-132 - 26 * s * k, 0, 34};
      R[BoneUpperArmR] = {-132 + 26 * s * k, 0, -34};
      R[BoneForearmL] = {-52 + 18 * s * k, -30, 0};
      R[BoneForearmR] = {-52 - 18 * s * k, 30, 0};
      R[BoneThighL] = {-4 - 22 * std::max(0.0f, s) * k, 0, 14 + 18 * std::max(0.0f, s) * k};
      R[BoneThighR] = {-4 - 22 * std::max(0.0f, -s) * k, 0, -14 - 18 * std::max(0.0f, -s) * k};
      R[BoneShinL] = {6 + 46 * std::max(0.0f, s) * k, 0, 0};
      R[BoneShinR] = {6 + 46 * std::max(0.0f, -s) * k, 0, 0};
      R[BoneFootL] = R[BoneFootR] = {62, 0, 0};
      break;
    }
    case Anim::WallIdle:
    case Anim::WallMove:
    case Anim::Knock: {
      float mv = in.anim == Anim::WallMove ? 1.0f : 0.0f;
      R[BoneChest] = {-3, in.side * 5, 0};
      R[BoneHead] = {2, in.side * 52, 0};
      R[BoneUpperArmL] = {12, 0, 30};
      R[BoneUpperArmR] = {12, 0, -30};
      R[BoneForearmL] = {-8, 0, 6};
      R[BoneForearmR] = {-8, 0, -6};
      R[BoneThighL] = {-9, 8, 9 + 13 * s * mv};
      R[BoneThighR] = {-9, -8, -9 + 13 * s * mv};
      R[BoneShinL] = {18, 0, 0};
      R[BoneShinR] = {18, 0, 0};
      R[BoneFootL] = {-9, 0, -8};
      R[BoneFootR] = {-9, 0, 8};
      if (in.anim == Anim::Knock) {
        float k = std::sin(animTime_ * 26.0f);
        R[BoneHead] = {2, -in.side * 35, 0};
        R[BoneUpperArmR] = {30, 0, -46};
        R[BoneForearmR] = {-52 + 26 * k, -60, 0};
      }
      break;
    }
    case Anim::Use: {
      float w = std::sin(t * 9.0f);
      kneel();
      R[BoneChest] = {26, 3 * w, 0};
      R[BoneHead] = {12, 0, 0};
      R[BoneUpperArmL] = {-58 + 4 * w, 0, 4};
      R[BoneForearmL] = {-34, -22, 0};
      R[BoneUpperArmR] = {-58 - 5 * w, 0, -4};
      R[BoneForearmR] = {-34 + 6 * w, 22, 0};
      break;
    }
    case Anim::Choke: {
      float w = std::sin(t * 11.0f);
      R[BonePelvis] = {-6, 0, 0};
      R[BoneChest] = {-6 + w, 4 * w, 0};
      R[BoneHead] = {12, 14, 0};
      R[BoneUpperArmR] = {-74, 34, -12};
      R[BoneForearmR] = {-84, 40, 0};
      R[BoneUpperArmL] = {-64, -26, 10};
      R[BoneForearmL] = {-96, -36, 0};
      R[BoneThighL] = {-20, 6, 8};
      R[BoneThighR] = {12, -6, -8};
      R[BoneShinL] = {24, 0, 0};
      R[BoneShinR] = {12, 0, 0};
      R[BoneFootL] = {-4, 0, 0};
      R[BoneFootR] = {-24, 0, 0};
      break;
    }
    case Anim::Choked: {
      float w = std::sin(t * 17.0f);
      R[BonePelvis] = {-12, 0, 0};
      R[BoneChest] = {-8, 5 * w, 0};
      R[BoneHead] = {-22, 6 * w, 0};
      R[BoneUpperArmL] = {-74, -24, 16 + 4 * w};
      R[BoneForearmL] = {-118, -20, 0};
      R[BoneUpperArmR] = {-74, 24, -16 + 4 * w};
      R[BoneForearmR] = {-118, 20, 0};
      R[BoneThighL] = {-14 + 9 * w, 0, 4};
      R[BoneThighR] = {-4 - 9 * w, 0, -4};
      R[BoneShinL] = {34, 0, 0};
      R[BoneShinR] = {30, 0, 0};
      break;
    }
    case Anim::Surprised: {
      float k = std::max(0.0f, 1.0f - animTime_ * 2.2f);
      R[BoneChest] = {-9 * k, 0, 0};
      R[BoneHead] = {-8 * k, 0, 0};
      R[BoneThighL] = {-16 * k - 4, 0, 9};
      R[BoneThighR] = {6 * k, 0, -9};
      R[BoneShinL] = {26 * k + 6, 0, 0};
      R[BoneShinR] = {16 * k + 6, 0, 0};
      R[BoneUpperArmL] = {-34, 0, 40 * k + 10};
      R[BoneUpperArmR] = {-20, 0, -44 * k - 10};
      R[BoneForearmL] = {-70, -30, 0};
      R[BoneForearmR] = {-72, 20, 0};
      p.offset.y = 0.10f * std::sin(saturate(animTime_ * 3.5f) * kPi);
      break;
    }
    case Anim::Death: {
      float k = smooth(0, 0.65f, animTime_);
      R[BonePelvis] = {-88 * k, 0, 0};
      R[BoneChest] = {6, 6, 0};
      R[BoneHead] = {8, 28 * k, 0};
      R[BoneUpperArmL] = {-20 * (1 - k), 0, 20 + 48 * k};
      R[BoneUpperArmR] = {-60 * (1 - k) + 8, 0, -20 - 26 * k};
      R[BoneForearmL] = {-34, 0, 0};
      R[BoneForearmR] = {-64, 30, 0};
      R[BoneThighL] = {-34 * k + 4, 0, 14};
      R[BoneThighR] = {-8, 0, -8};
      R[BoneShinL] = {58 * k + 10 * (1 - k), 0, 0};
      R[BoneShinR] = {14, 0, 0};
      R[BoneFootL] = R[BoneFootR] = {20, 0, 0};
      p.offset.z = -0.35f * k;
      break;
    }
    case Anim::DeathFront: {
      float k = smooth(0, 0.8f, animTime_), kn = smooth(0, 0.35f, animTime_);
      R[BonePelvis] = {88 * k, 0, 0};
      R[BoneChest] = {10 * (1 - k), 0, 0};
      R[BoneHead] = {20 * (1 - k) - 4, 48 * k, 0};
      R[BoneUpperArmL] = {-130 * k, 0, 26};
      R[BoneUpperArmR] = {-24 * k, 0, -24};
      R[BoneForearmL] = {-42, 0, 0};
      R[BoneForearmR] = {-30, 0, 0};
      R[BoneThighL] = {-52 * kn * (1 - k), 0, 10};
      R[BoneThighR] = {-40 * kn * (1 - k) - 14 * k, 0, -12};
      R[BoneShinL] = {110 * kn * (1 - k) + 6, 0, 0};
      R[BoneShinR] = {100 * kn * (1 - k) + 26 * k, 0, 0};
      R[BoneFootL] = R[BoneFootR] = {50 * k, 0, 0};
      p.offset.z = 0.25f * k;
      break;
    }
  }

  float ap = in.aimPitch * RAD2DEG;
  if (in.aiming && in.hold == Hold::Pistol) {
    p.weaponAim = 1;
    bool prone = in.anim == Anim::CrawlIdle || in.anim == Anim::Crawl;
    if (prone) {
      R[BoneUpperArmR] = {-172 - ap, 8, -6};
      R[BoneForearmR] = {-4, 0, 0};
      R[BoneUpperArmL] = {-166 - ap, -14, 6};
      R[BoneForearmL] = {-16, 0, 0};
    } else {
      R[BoneChest].x = R[BoneChest].x * 0.4f + 2;
      R[BoneChest].y = -16;
      R[BoneHead] = {2, 14, 0};
      float lean = R[BoneChest].x + R[BonePelvis].x;
      R[BoneUpperArmR] = {-86 - ap - lean, 21, -4};
      R[BoneForearmR] = {-5, 0, 0};
      R[BoneUpperArmL] = {-76 - ap - lean, -12, 4};
      R[BoneForearmL] = {-22, -38, 0};
    }
  }
  if (in.aiming && in.hold == Hold::Rifle) {
    p.weaponAim = 1;
    R[BoneChest].x = 6;
    R[BoneChest].y = -24;
    R[BoneHead] = {6, 22, 6};
    R[BoneUpperArmR] = {-58 - ap, 10, -26};
    R[BoneForearmR] = {-76, 26, 0};
    R[BoneUpperArmL] = {-74 - ap, 2, 8};
    R[BoneForearmL] = {-26, 10, 0};
  }
  R[BoneHead].y += in.headYaw * RAD2DEG;
  R[BoneHead].x -= in.headPitch * RAD2DEG;
  return p;
}

void Animator::update(const AnimInput& in, float dt) {
  if (in.anim != in_.anim) animTime_ = 0;
  in_ = in;
  time_ += dt;
  animTime_ += dt;
  float prev = phase_;
  float metres = in.anim == Anim::Run ? 1.05f : in.anim == Anim::Crawl ? 0.55f : in.anim == Anim::WallMove ? 0.5f : 0.72f;
  if (in.speed > 0.05f) phase_ += in.speed / metres * kPi * dt;
  stepped_ = std::floor(phase_ / kPi - 0.5f) != std::floor(prev / kPi - 0.5f);

  Pose target = evaluate(in);
  float rate = fresh_ ? 1000.0f : 16.0f;
  if (in.anim == Anim::Run || in.anim == Anim::Walk) rate = fresh_ ? 1000.0f : 26.0f;
  float k = damp(rate, dt), ka = damp(in.aiming ? 34.0f : 12.0f, dt);
  for (int i = 0; i < BoneCount; i++) {
    bool arm = i >= BoneUpperArmL && i <= BoneForearmR;
    pose_.rot[i] = mix3(pose_.rot[i], target.rot[i], arm ? std::max(k * 0.9f, ka) : k);
  }
  pose_.offset = mix3(pose_.offset, target.offset, k);
  pose_.weaponAim = mixf(pose_.weaponAim, target.weaponAim, ka);
  hit_ = std::max(0.0f, hit_ - dt * 3.5f);
  recoil_ = std::max(0.0f, recoil_ - dt * 9.0f);
  fresh_ = fresh_ && time_ < dt * 1.5f;
}

void Animator::solve(Vector3 feet, float yaw) {
  Pose p = pose_;
  if (hit_ > 0) {
    float h = hit_ * hit_;
    p.rot[BoneChest].x -= 26 * h;
    p.rot[BoneChest].y += 18 * h;
    p.rot[BoneHead].x -= 18 * h;
    p.rot[BoneUpperArmL].z += 34 * h;
    p.rot[BoneUpperArmR].z -= 22 * h;
  }
  if (recoil_ > 0) {
    p.rot[BoneUpperArmR].x -= 16 * recoil_;
    p.rot[BoneForearmR].x -= 10 * recoil_;
    p.rot[BoneUpperArmL].x -= 12 * recoil_;
    p.rot[BoneChest].x -= 4 * recoil_;
  }
  std::array<Matrix, BoneCount> m;
  auto child = [&](int b, int parent, float x, float y, float z) {
    m[b] = MatrixMultiply(MatrixMultiply(boneRot(p.rot[b]), at(x, y, z)), m[parent]);
  };
  m[BonePelvis] = boneRot(p.rot[BonePelvis]);
  child(BoneChest, BonePelvis, 0, kChestY, 0);
  child(BoneHead, BoneChest, 0, kNeckY, 0);
  child(BoneUpperArmL, BoneChest, kShoulderX, kShoulderY, 0);
  child(BoneUpperArmR, BoneChest, -kShoulderX, kShoulderY, 0);
  child(BoneForearmL, BoneUpperArmL, 0, -kUpperArm, 0);
  child(BoneForearmR, BoneUpperArmR, 0, -kUpperArm, 0);
  child(BoneThighL, BonePelvis, kHipX, -0.04f, 0);
  child(BoneThighR, BonePelvis, -kHipX, -0.04f, 0);
  child(BoneShinL, BoneThighL, 0, -kThigh, 0);
  child(BoneShinR, BoneThighR, 0, -kThigh, 0);
  child(BoneFootL, BoneShinL, 0, -kShin, 0);
  child(BoneFootR, BoneShinR, 0, -kShin, 0);

  // Keep the lowest contact point on the ground.
  float low = 1e9f;
  auto touch = [&](int b, Vector3 v) { low = std::min(low, Vector3Transform(v, m[b]).y); };
  for (int f : {BoneFootL, BoneFootR}) {
    touch(f, {0, -kAnkle, -0.06f});
    touch(f, {0, -kAnkle, 0.17f});
  }
  for (int s : {BoneShinL, BoneShinR}) touch(s, {0, 0.0f, 0.065f});
  for (float z : {-0.11f, 0.12f}) {
    touch(BonePelvis, {0, 0, z});
    touch(BoneChest, {0, 0.25f, z});
  }
  Matrix root = MatrixMultiply(MatrixMultiply(at(p.offset.x, p.offset.y - low, p.offset.z), MatrixRotateY(yaw)),
                               at(feet.x, feet.y, feet.z));
  for (int i = 0; i < BoneCount; i++) world_[i] = MatrixMultiply(m[i], root);

  // Bandana tails trail behind the knot.
  Vector3 knot = Vector3Transform({0, 0.255f, -0.115f}, world_[BoneHead]);
  Vector3 back = Vector3Transform({0, 0.20f, -0.30f}, world_[BoneHead]) - knot;
  for (int t = 0; t < 2; t++) {
    Vector3 anchor = knot;
    for (int i = 0; i < 3; i++) {
      Vector3& q = tail_[t][i];
      if (Vector3Distance(q, knot) > 1.5f) q = knot + back * (0.3f * (i + 1));
      float flutter = std::sin(time_ * (5.0f + in_.speed * 2.0f) + i * 1.3f + t * 2.0f) * (0.01f + 0.006f * in_.speed);
      Vector3 want = anchor + Vector3Normalize(back + Vector3{flutter * 3, -0.13f - 0.05f * i, 0}) * 0.095f;
      q = mix3(q, want, 0.28f);
      Vector3 d = q - anchor;
      q = anchor + Vector3Normalize(d) * 0.095f;
      anchor = q;
    }
  }
}

Matrix Animator::weaponMatrix(Hold h) const {
  if (h == Hold::Pistol) {
    // Barrel follows the forearm when aiming.
    Matrix local = MatrixMultiply(MatrixRotateX((90.0f - 2.0f) * DEG2RAD), at(0, -0.31f, 0.035f));
    return MatrixMultiply(local, world_[BoneForearmR]);
  }
  // The rifle is attached to the chest and blends between port arms and shouldered.
  float k = pose_.weaponAim;
  Vector3 pos = mix3({-0.02f, 0.17f, 0.205f}, {-0.115f, 0.375f, 0.27f}, k);
  Matrix r = MatrixMultiply(MatrixRotateX(mixf(-38, -4, k) * DEG2RAD), MatrixRotateY(mixf(74, 24, k) * DEG2RAD));
  float pitch = k * in_.aimPitch;
  r = MatrixMultiply(r, MatrixRotateX(-pitch));
  return MatrixMultiply(MatrixMultiply(r, at(pos.x, pos.y, pos.z)), world_[BoneChest]);
}

Vector3 Animator::muzzle(Hold h) const {
  return Vector3Transform(h == Hold::Rifle ? Vector3{0, 0.035f, 0.55f} : Vector3{0, 0.035f, 0.26f}, weaponMatrix(h));
}

void Animator::draw(Renderer& r, const CharacterModel& m, Hold hold, bool sup, const DrawParams& p, bool hideHead) const {
  for (int i = 0; i < BoneCount; i++) {
    if (hideHead && i == BoneHead) continue;
    r.draw(m.bone(i), m.texture(), world_[i], p);
  }
  if (hold == Hold::Pistol) {
    Matrix w = weaponMatrix(hold);
    r.draw(m.pistol(), m.texture(), w, p);
    if (sup) r.draw(m.suppressor(), m.texture(), w, p);
  } else if (hold == Hold::Rifle) r.draw(m.rifle(), m.texture(), weaponMatrix(hold), p);

  if (m.look().headgear == Headgear::Bandana && !hideHead) {
    Color c = mulColor(m.look().accent, 0.62f);
    c.a = 255;
    for (int t = 0; t < 2; t++) {
      Vector3 a = Vector3Transform({0, 0.255f, -0.115f}, world_[BoneHead]);
      for (int i = 0; i < 3; i++) {
        r.line(a, tail_[t][i], 0.034f, c, Blend::Alpha);
        a = tail_[t][i];
      }
    }
  }
}

}  // namespace eng
