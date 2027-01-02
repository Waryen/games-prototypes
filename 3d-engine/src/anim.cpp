#include "engine/engine.hpp"

#include "raymath.h"

namespace eng {

static void addVert(MeshBuilder& b, Vector3 p, Vector3 n, float u, float v, Color c) {
  b.positions.insert(b.positions.end(), {p.x, p.y, p.z});
  b.normals.insert(b.normals.end(), {n.x, n.y, n.z});
  b.uvs.insert(b.uvs.end(), {u, v});
  b.colors.insert(b.colors.end(), {c.r, c.g, c.b, c.a});
}

// Tube along -Y, origin at the top joint so limbs rotate from the socket.
static void addTube(MeshBuilder& b, float len, float r0, float r1, int sides, Color c, float v0, float v1) {
  for (int i = 0; i < sides; i++) {
    float a0 = (float)i / sides * TAU_F;
    float a1 = (float)(i + 1) / sides * TAU_F;
    Vector3 n0{std::cos(a0), 0, std::sin(a0)};
    Vector3 n1{std::cos(a1), 0, std::sin(a1)};
    Vector3 p00{n0.x * r0, 0, n0.z * r0};
    Vector3 p10{n1.x * r0, 0, n1.z * r0};
    Vector3 p11{n1.x * r1, -len, n1.z * r1};
    Vector3 p01{n0.x * r1, -len, n0.z * r1};
    unsigned short base = (unsigned short)(b.positions.size() / 3);
    float u0 = (float)i / sides, u1 = (float)(i + 1) / sides;
    addVert(b, p00, n0, u0, v0, c);
    addVert(b, p10, n1, u1, v0, c);
    addVert(b, p11, n1, u1, v1, c);
    addVert(b, p01, n0, u0, v1, c);
    b.indices.insert(b.indices.end(), {base, (unsigned short)(base + 1), (unsigned short)(base + 2), base,
                                       (unsigned short)(base + 2), (unsigned short)(base + 3)});
  }
}

static void addCap(MeshBuilder& b, float y, float r, int sides, Vector3 n, Color c) {
  unsigned short center = (unsigned short)(b.positions.size() / 3);
  addVert(b, {0, y, 0}, n, 0.5f, 0.5f, c);
  for (int i = 0; i <= sides; i++) {
    float a = (float)i / sides * TAU_F;
    addVert(b, {std::cos(a) * r, y, std::sin(a) * r}, n, 0.5f + std::cos(a) * 0.5f, 0.5f + std::sin(a) * 0.5f, c);
  }
  for (int i = 0; i < sides; i++) {
    if (n.y >= 0) b.indices.insert(b.indices.end(), {center, (unsigned short)(center + 1 + i), (unsigned short)(center + 2 + i)});
    else b.indices.insert(b.indices.end(), {center, (unsigned short)(center + 2 + i), (unsigned short)(center + 1 + i)});
  }
}

static Mesh tubeMesh(float len, float r0, float r1, Color c) {
  MeshBuilder b;
  addTube(b, len, r0, r1, 8, c, 0, 1);
  addCap(b, 0, r0, 8, {0, 1, 0}, c);
  addCap(b, -len, r1, 8, {0, -1, 0}, c);
  return mbUpload(b);
}

static Mesh sphereMesh(float r, int rings, int segs, Color c) {
  MeshBuilder b;
  for (int y = 0; y < rings; y++) {
    float v0 = (float)y / rings, v1 = (float)(y + 1) / rings;
    float p0 = v0 * PI_F, p1 = v1 * PI_F;
    for (int x = 0; x < segs; x++) {
      float u0 = (float)x / segs, u1 = (float)(x + 1) / segs;
      float a0 = u0 * TAU_F, a1 = u1 * TAU_F;
      auto pt = [&](float p, float a) {
        return Vector3{std::sin(p) * std::cos(a) * r, std::cos(p) * r, std::sin(p) * std::sin(a) * r};
      };
      Vector3 q00 = pt(p0, a0), q10 = pt(p0, a1), q11 = pt(p1, a1), q01 = pt(p1, a0);
      unsigned short base = (unsigned short)(b.positions.size() / 3);
      addVert(b, q00, vnorm(q00), u0, v0, c);
      addVert(b, q10, vnorm(q10), u1, v0, c);
      addVert(b, q11, vnorm(q11), u1, v1, c);
      addVert(b, q01, vnorm(q01), u0, v1, c);
      b.indices.insert(b.indices.end(), {base, (unsigned short)(base + 2), (unsigned short)(base + 1), base,
                                         (unsigned short)(base + 3), (unsigned short)(base + 2)});
    }
  }
  return mbUpload(b);
}

static Mesh torsoMesh(Color suit, Color shade) {
  MeshBuilder b;
  // Waist -> chest -> shoulders, slightly wider at the chest.
  const int sides = 8;
  const float ys[4] = {0.00f, 0.16f, 0.34f, 0.46f};
  const float rx[4] = {0.15f, 0.17f, 0.20f, 0.18f};
  const float rz[4] = {0.11f, 0.12f, 0.13f, 0.12f};
  for (int ring = 0; ring < 3; ring++) {
    for (int i = 0; i < sides; i++) {
      float a0 = (float)i / sides * TAU_F;
      float a1 = (float)(i + 1) / sides * TAU_F;
      auto pt = [&](int r, float a) { return Vector3{std::cos(a) * rx[r], ys[r], std::sin(a) * rz[r]}; };
      Vector3 p00 = pt(ring, a0), p10 = pt(ring, a1), p11 = pt(ring + 1, a1), p01 = pt(ring + 1, a0);
      Vector3 n = vnorm(Vector3{std::cos((a0 + a1) * 0.5f), 0.15f, std::sin((a0 + a1) * 0.5f)});
      Color c = ring == 1 ? suit : shade;
      unsigned short base = (unsigned short)(b.positions.size() / 3);
      float u0 = (float)i / sides, u1 = (float)(i + 1) / sides;
      addVert(b, p00, n, u0, (float)ring / 3, c);
      addVert(b, p10, n, u1, (float)ring / 3, c);
      addVert(b, p11, n, u1, (float)(ring + 1) / 3, c);
      addVert(b, p01, n, u0, (float)(ring + 1) / 3, c);
      b.indices.insert(b.indices.end(), {base, (unsigned short)(base + 1), (unsigned short)(base + 2), base,
                                         (unsigned short)(base + 2), (unsigned short)(base + 3)});
    }
  }
  return mbUpload(b);
}

static Mesh pelvisMesh(Color c) {
  MeshBuilder b;
  addTube(b, 0.16f, 0.16f, 0.15f, 8, c, 0, 0.3f);
  return mbUpload(b);
}

static Color faceTint(Vector3 p, Color skin, bool masked) {
  bool front = p.z > 0.03f;
  if (!front) return skin;
  if (masked) {
    if (p.y > 0.10f && p.y < 0.16f) return Color{36, 48, 46, 255};
    return Color{150, 154, 148, 255};
  }
  if (p.y > 0.12f && p.y < 0.17f && std::fabs(p.x) > 0.025f && std::fabs(p.x) < 0.07f)
    return Color{28, 26, 24, 255};
  if (p.y > 0.05f && p.y < 0.08f && std::fabs(p.x) < 0.03f) return Color{120, 72, 64, 255};
  return skin;
}

static Mesh headMesh(Color skin, bool masked) {
  MeshBuilder b;
  const int rings = 6, segs = 8;
  float r = 0.13f;
  for (int y = 0; y < rings; y++) {
    float v0 = (float)y / rings, v1 = (float)(y + 1) / rings;
    float p0 = v0 * PI_F, p1 = v1 * PI_F;
    for (int x = 0; x < segs; x++) {
      float u0 = (float)x / segs, u1 = (float)(x + 1) / segs;
      float a0 = u0 * TAU_F, a1 = u1 * TAU_F;
      auto pt = [&](float p, float a) {
        float sx = std::sin(p) * std::cos(a);
        float sz = std::sin(p) * std::sin(a);
        if (sz > 0.15f) sz *= 0.82f;
        return Vector3{sx * r * 0.92f, 0.02f + std::cos(p) * r * 1.05f, sz * r};
      };
      Vector3 q00 = pt(p0, a0), q10 = pt(p0, a1), q11 = pt(p1, a1), q01 = pt(p1, a0);
      unsigned short base = (unsigned short)(b.positions.size() / 3);
      addVert(b, q00, vnorm(q00), u0, v0, faceTint(q00, skin, masked));
      addVert(b, q10, vnorm(q10), u1, v0, faceTint(q10, skin, masked));
      addVert(b, q11, vnorm(q11), u1, v1, faceTint(q11, skin, masked));
      addVert(b, q01, vnorm(q01), u0, v1, faceTint(q01, skin, masked));
      b.indices.insert(b.indices.end(), {base, (unsigned short)(base + 2), (unsigned short)(base + 1), base,
                                         (unsigned short)(base + 3), (unsigned short)(base + 2)});
    }
  }
  return mbUpload(b);
}

static Mesh bootMesh(Color c) {
  MeshBuilder b;
  mbBox(b, {0, -0.05f, 0.04f}, {0.12f, 0.10f, 0.24f}, c, 1.0f);
  mbBox(b, {0, -0.09f, 0.10f}, {0.11f, 0.05f, 0.10f}, c, 1.0f);
  return mbUpload(b);
}

static Mesh handMesh(Color c) {
  MeshBuilder b;
  mbBox(b, {0, -0.05f, 0.01f}, {0.07f, 0.09f, 0.05f}, c, 1.0f);
  mbBox(b, {0.03f, -0.04f, 0.03f}, {0.025f, 0.06f, 0.03f}, c, 1.0f);
  return mbUpload(b);
}

static Mesh rifleMesh() {
  MeshBuilder b;
  Color metal{70, 74, 72, 255};
  Color dark{36, 38, 36, 255};
  mbBox(b, {0, 0, 0.18f}, {0.05f, 0.07f, 0.55f}, metal, 1);
  mbBox(b, {0, 0.01f, 0.48f}, {0.03f, 0.03f, 0.22f}, dark, 1);
  mbBox(b, {0, -0.06f, 0.10f}, {0.035f, 0.10f, 0.08f}, dark, 1);
  mbBox(b, {0, -0.02f, -0.08f}, {0.04f, 0.08f, 0.16f}, metal, 1);
  mbBox(b, {0, 0.05f, 0.16f}, {0.025f, 0.03f, 0.12f}, dark, 1);
  return mbUpload(b);
}

static Mesh pistolMesh() {
  MeshBuilder b;
  Color metal{48, 50, 54, 255};
  mbBox(b, {0, 0, 0.08f}, {0.035f, 0.05f, 0.18f}, metal, 1);
  mbBox(b, {0, -0.05f, 0.01f}, {0.03f, 0.09f, 0.04f}, metal, 1);
  return mbUpload(b);
}

static unsigned char clampb(int v) { return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

static Texture2D paintSuit(Color base, Color accent, bool camo, unsigned seed) {
  const int S = 128;
  Image img = GenImageColor(S, S, base);
  unsigned s = seed;
  auto rnd = [&]() {
    s = s * 1664525u + 1013904223u;
    return (s >> 8) / 16777215.0f;
  };
  for (int y = 0; y < S; y++) {
    for (int x = 0; x < S; x++) {
      float n = rnd();
      int r = base.r, g = base.g, b = base.b;
      // Vertical fold shading.
      float fold = 0.5f + 0.5f * std::sin(x * 0.35f + std::sin(y * 0.08f) * 1.4f);
      r = (int)(r * (0.78f + fold * 0.28f));
      g = (int)(g * (0.78f + fold * 0.28f));
      b = (int)(b * (0.78f + fold * 0.28f));
      if (camo) {
        float blob = std::sin(x * 0.11f + y * 0.07f) + std::sin(x * 0.05f - y * 0.13f);
        if (blob > 0.35f) {
          r = accent.r;
          g = accent.g;
          b = accent.b;
        } else if (blob < -0.55f) {
          r = (int)(base.r * 0.72f);
          g = (int)(base.g * 0.74f);
          b = (int)(base.b * 0.70f);
        }
      }
      if ((y % 32) < 2) {
        r -= 18;
        g -= 18;
        b -= 16;
      }
      r += (int)((n - 0.5f) * 10);
      ImageDrawPixel(&img, x, y, Color{clampb(r), clampb(g), clampb(b), 255});
    }
  }
  // Harness straps for the operative suit.
  if (!camo) {
    for (int y = 18; y < 110; y++) {
      for (int x = 28; x < 36; x++) ImageDrawPixel(&img, x, y, Color{28, 32, 38, 255});
      for (int x = 90; x < 98; x++) ImageDrawPixel(&img, x, y, Color{28, 32, 38, 255});
    }
    for (int x = 20; x < 108; x++)
      for (int y = 54; y < 60; y++) ImageDrawPixel(&img, x, y, Color{32, 36, 42, 255});
  }
  return texFromImage(img, true);
}

static Texture2D paintFace(Color skin, bool masked) {
  const int S = 64;
  Image img = GenImageColor(S, S, skin);
  auto fill = [&](int x0, int y0, int x1, int y1, Color c) {
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++)
        if (x >= 0 && y >= 0 && x < S && y < S) ImageDrawPixel(&img, x, y, c);
  };
  // Front of the head sits around the middle of a spherical UV.
  if (masked) {
    fill(0, 0, S, S, Color{168, 172, 166, 255});
    fill(18, 26, 46, 34, Color{40, 48, 46, 255});  // visor band
    fill(22, 28, 30, 32, Color{90, 140, 130, 255});
    fill(34, 28, 42, 32, Color{90, 140, 130, 255});
    fill(16, 40, 48, 52, Color{120, 124, 118, 255});
  } else {
    fill(20, 26, 28, 31, Color{30, 28, 26, 255});
    fill(36, 26, 44, 31, Color{30, 28, 26, 255});
    fill(22, 27, 25, 29, Color{210, 210, 200, 255});
    fill(38, 27, 41, 29, Color{210, 210, 200, 255});
    fill(30, 32, 34, 40, Color{(unsigned char)(skin.r - 20), (unsigned char)(skin.g - 24), (unsigned char)(skin.b - 20), 255});
    fill(26, 44, 38, 47, Color{120, 70, 64, 255});
    fill(18, 22, 30, 25, Color{60, 46, 36, 255});
    fill(34, 22, 46, 25, Color{60, 46, 36, 255});
  }
  return texFromImage(img, false);
}

static int meshTris(Mesh m) { return m.triangleCount; }

void CharacterRig::build(const CharacterPalette& pal, CharacterRole role) {
  pal_ = pal;
  role_ = role;
  bool guard = role == CharacterRole::Guard;
  Color suit = pal.suit;
  Color shade{clampb(suit.r + 16), clampb(suit.g + 16), clampb(suit.b + 18), 255};
  Color limb = guard ? pal.suit : pal.suit;
  Color skin = guard ? Color{168, 172, 166, 255} : pal.skin;
  Color glove = guard ? Color{70, 74, 68, 255} : Color{28, 32, 38, 255};

  pelvis_ = pelvisMesh(suit);
  torso_ = torsoMesh(suit, shade);
  neck_ = tubeMesh(0.08f, 0.055f, 0.06f, skin);
  head_ = headMesh(skin, guard);
  upperArm_ = tubeMesh(0.32f, 0.062f, 0.052f, limb);
  forearm_ = tubeMesh(0.30f, 0.050f, 0.044f, guard ? limb : skin);
  hand_ = handMesh(glove);
  thigh_ = tubeMesh(0.42f, 0.082f, 0.068f, limb);
  shin_ = tubeMesh(0.40f, 0.064f, 0.054f, limb);
  boot_ = bootMesh(pal.boot);
  joint_ = sphereMesh(0.055f, 4, 6, shade);
  bandana_ = tubeMesh(0.045f, 0.138f, 0.138f, pal.accent);
  tail_ = tubeMesh(0.34f, 0.028f, 0.010f, pal.accent);
  strap_ = tubeMesh(0.42f, 0.018f, 0.018f, Color{24, 28, 34, 255});
  pouch_ = tubeMesh(0.10f, 0.05f, 0.045f, Color{36, 40, 46, 255});
  holster_ = tubeMesh(0.14f, 0.04f, 0.035f, Color{30, 28, 26, 255});
  helmet_ = sphereMesh(0.118f, 4, 8, Color{176, 180, 172, 255});
  goggle_ = tubeMesh(0.035f, 0.145f, 0.145f, Color{28, 36, 34, 255});
  vest_ = torsoMesh(pal.vest, pal.vest);
  rifle_ = rifleMesh();
  pistol_ = pistolMesh();

  suitTex_ = paintSuit(pal.suit, pal.vest, guard, guard ? 41u : 17u);
  faceTex_ = paintFace(pal.skin, guard);
  gearTex_ = paintSuit(pal.vest, pal.accent, false, 9u);

  tris_ = meshTris(pelvis_) + meshTris(torso_) + meshTris(neck_) + meshTris(head_) + meshTris(upperArm_) * 2 +
          meshTris(forearm_) * 2 + meshTris(hand_) * 2 + meshTris(thigh_) * 2 + meshTris(shin_) * 2 + meshTris(boot_) * 2 +
          meshTris(joint_) * 8;
  if (guard) tris_ += meshTris(helmet_) + meshTris(goggle_) + meshTris(vest_) + meshTris(rifle_);
  else tris_ += meshTris(bandana_) + meshTris(tail_) * 2 + meshTris(strap_) * 2 + meshTris(pouch_) + meshTris(holster_) +
                meshTris(pistol_);
}

void CharacterRig::unload() {
  UnloadMesh(pelvis_);
  UnloadMesh(torso_);
  UnloadMesh(neck_);
  UnloadMesh(head_);
  UnloadMesh(upperArm_);
  UnloadMesh(forearm_);
  UnloadMesh(hand_);
  UnloadMesh(thigh_);
  UnloadMesh(shin_);
  UnloadMesh(boot_);
  UnloadMesh(joint_);
  UnloadMesh(bandana_);
  UnloadMesh(tail_);
  UnloadMesh(strap_);
  UnloadMesh(pouch_);
  UnloadMesh(holster_);
  UnloadMesh(helmet_);
  UnloadMesh(goggle_);
  UnloadMesh(vest_);
  UnloadMesh(rifle_);
  UnloadMesh(pistol_);
  UnloadTexture(suitTex_);
  UnloadTexture(faceTex_);
  UnloadTexture(gearTex_);
}

void CharacterRig::update(float dt, AnimState state, float moveSpeed) {
  state_ = state;
  float rate = 1.0f;
  if (state == AnimState::Walk || state == AnimState::Crouch) rate = 1.15f;
  if (state == AnimState::Run) rate = 1.55f;
  if (state == AnimState::Crawl) rate = 0.9f;
  time_ += dt * rate * (0.7f + moveSpeed * 0.25f);
  idlePhase_ += dt;
  if (state == AnimState::Shoot) shootT_ = 0.16f;
  if (state == AnimState::Hit) hitT_ = 0.24f;
  if (shootT_ > 0) shootT_ -= dt;
  if (hitT_ > 0) hitT_ -= dt;
  if (state == AnimState::Death) deathT_ = clampf(deathT_ + dt * 1.8f, 0.0f, 1.0f);
  else deathT_ = 0;
  if (state == AnimState::Crawl) height_ = 0.46f;
  else if (state == AnimState::Crouch || state == AnimState::WallHug) height_ = 1.15f;
  else height_ = 1.74f;
}

static Matrix local(Vector3 pos, Vector3 rotDeg) {
  Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
  Matrix r = MatrixRotateXYZ({rotDeg.x * DEG2RAD, rotDeg.y * DEG2RAD, rotDeg.z * DEG2RAD});
  return MatrixMultiply(r, t);
}

void CharacterRig::draw(Renderer& renderer, Vector3 feet, float yaw, bool visible, float scale) {
  if (!visible) return;
  (void)scale;
  bool guard = role_ == CharacterRole::Guard;
  float swing = std::sin(time_ * 7.2f);
  float swing2 = std::sin(time_ * 7.2f + PI_F);
  float crouch = 0, crawl = 0, aim = 0, hug = 0, yawn = 0;
  float legAmp = 26.0f, armAmp = 22.0f, knee = 8.0f;
  float bob = 0;

  if (state_ == AnimState::Walk) {
    bob = std::fabs(swing) * 0.025f;
    legAmp = 28.0f;
    knee = 18.0f;
  } else if (state_ == AnimState::Run) {
    bob = std::fabs(swing) * 0.045f;
    legAmp = 38.0f;
    armAmp = 34.0f;
    knee = 28.0f;
  } else if (state_ == AnimState::Crouch) {
    crouch = 1;
    legAmp = 16.0f;
    knee = 32.0f;
    armAmp = 10.0f;
  } else if (state_ == AnimState::Crawl) {
    crawl = 1;
    crouch = 1;
    legAmp = 12.0f;
  } else if (state_ == AnimState::Aim || state_ == AnimState::Shoot || shootT_ > 0) {
    aim = 1;
    swing = swing2 = 0;
  } else if (state_ == AnimState::WallHug) {
    hug = 1;
    crouch = 0.35f;
    swing = swing2 = 0;
  } else if (state_ == AnimState::Yawn) {
    yawn = 1;
    swing = swing2 = 0;
  } else if (state_ == AnimState::Look || state_ == AnimState::Idle) {
    swing = std::sin(time_ * 1.6f) * 0.12f;
    swing2 = -swing;
    legAmp = 3.0f;
    armAmp = 4.0f;
  }

  Matrix root = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(feet.x, feet.y, feet.z));
  if (deathT_ > 0) root = MatrixMultiply(MatrixRotateX(deathT_ * 1.5f), root);
  if (crawl > 0) {
    root = MatrixMultiply(MatrixRotateX(-1.25f), root);
    root = MatrixMultiply(MatrixTranslate(0, 0.18f, 0.2f), root);
  }
  if (hug > 0) root = MatrixMultiply(MatrixRotateY(1.35f), root);
  if (hitT_ > 0) root = MatrixMultiply(MatrixRotateZ(hitT_ * 0.6f), root);

  float hipY = crawl > 0 ? 0.22f : (crouch > 0.5f ? 0.62f : 0.92f + bob);
  float torsoPitch = crouch * 18.0f + (aim > 0 ? -6.0f : 0) + (hug > 0 ? -8.0f : 0);
  float lookYaw = (state_ == AnimState::Look || state_ == AnimState::Idle) ? std::sin(idlePhase_ * 0.7f) * 18.0f : 0;
  if (hug > 0) lookYaw = 40.0f;

  auto drawAt = [&](Mesh mesh, Texture2D tex, Matrix parent, Vector3 pos, Vector3 rot, Color tint) {
    renderer.drawMeshXform(mesh, tex, MatrixMultiply(local(pos, rot), parent), tint, false);
  };

  Matrix pelvis = MatrixMultiply(local({0, hipY, 0}, {crouch * 8.0f, swing * 4.0f, 0}), root);
  drawAt(pelvis_, suitTex_, pelvis, {0, 0, 0}, {0, 0, 0}, WHITE);

  Matrix torso = MatrixMultiply(local({0, 0.02f, 0}, {torsoPitch, -swing * 5.0f, 0}), pelvis);
  drawAt(torso_, suitTex_, torso, {0, 0, 0}, {0, 0, 0}, WHITE);
  if (guard) drawAt(vest_, gearTex_, torso, {0, 0.02f, 0}, {0, 0, 0}, WHITE);
  else {
    drawAt(strap_, gearTex_, torso, {-0.08f, 0.42f, 0.02f}, {12, 0, 18}, WHITE);
    drawAt(strap_, gearTex_, torso, {0.08f, 0.42f, 0.02f}, {12, 0, -18}, WHITE);
    drawAt(pouch_, gearTex_, pelvis, {0.14f, -0.02f, 0.08f}, {0, 0, 0}, WHITE);
    drawAt(holster_, gearTex_, pelvis, {-0.15f, -0.04f, 0.02f}, {10, 0, 0}, WHITE);
  }

  Matrix neck = MatrixMultiply(local({0, 0.46f, 0}, {crouch * 6.0f, lookYaw, 0}), torso);
  drawAt(neck_, faceTex_, neck, {0, 0.02f, 0}, {0, 0, 0}, WHITE);
  Matrix head = MatrixMultiply(local({0, 0.08f, 0}, {aim > 0 ? -4.0f : 0, 0, 0}), neck);
  drawAt(head_, Texture2D{}, head, {0, 0, 0}, {0, 0, 0}, WHITE);
  if (guard) {
    // Cap sits on the crown so the balaclava and visor stay visible.
    drawAt(helmet_, Texture2D{}, head, {0, 0.24f, -0.015f}, {0, 0, 0}, Color{220, 224, 216, 255});
    drawAt(goggle_, Texture2D{}, head, {0, 0.138f, 0.02f}, {90, 0, 0}, WHITE);
  } else {
    drawAt(bandana_, Texture2D{}, head, {0, 0.155f, 0}, {0, 0, 0}, WHITE);
    float flap = std::sin(time_ * 6.0f) * 14.0f;
    drawAt(tail_, Texture2D{}, head, {-0.05f, 0.13f, -0.11f}, {62 + flap, 18, 8}, WHITE);
    drawAt(tail_, Texture2D{}, head, {0.05f, 0.13f, -0.11f}, {68 - flap, -18, -8}, WHITE);
  }

  float armL = aim > 0 ? -78.0f : swing * armAmp;
  float armR = aim > 0 ? -82.0f - (shootT_ > 0 ? 10.0f : 0) : swing2 * armAmp;
  float elbL = aim > 0 ? -20.0f : -12.0f - std::max(0.0f, swing) * 18.0f;
  float elbR = aim > 0 ? -28.0f : -12.0f - std::max(0.0f, swing2) * 18.0f;
  if (guard && aim <= 0 && crawl <= 0 && yawn <= 0) {
    armL = -48.0f + swing * 6.0f;
    armR = -58.0f + swing2 * 6.0f;
    elbL = -42.0f;
    elbR = -36.0f;
  }
  if (crawl > 0) {
    armL = 55.0f + swing * 20.0f;
    armR = 55.0f + swing2 * 20.0f;
    elbL = elbR = -30.0f;
  }
  if (yawn > 0) {
    armL = -140.0f;
    armR = -140.0f;
    elbL = elbR = -20.0f;
  }
  if (hug > 0) {
    armL = 10.0f;
    armR = -20.0f;
  }

  Matrix shL = MatrixMultiply(local({-0.20f, 0.40f, 0}, {armL, 0, 8}), torso);
  drawAt(joint_, suitTex_, shL, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(upperArm_, suitTex_, shL, {0, 0, 0}, {0, 0, 0}, WHITE);
  Matrix elbLM = MatrixMultiply(local({0, -0.30f, 0}, {elbL, 0, 0}), shL);
  drawAt(joint_, suitTex_, elbLM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(forearm_, suitTex_, elbLM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(hand_, faceTex_, elbLM, {0, -0.28f, 0}, {0, 0, 0}, WHITE);

  Matrix shR = MatrixMultiply(local({0.20f, 0.40f, 0}, {armR, 0, -8}), torso);
  drawAt(joint_, suitTex_, shR, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(upperArm_, suitTex_, shR, {0, 0, 0}, {0, 0, 0}, WHITE);
  Matrix elbRM = MatrixMultiply(local({0, -0.30f, 0}, {elbR, 0, 0}), shR);
  drawAt(joint_, suitTex_, elbRM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(forearm_, suitTex_, elbRM, {0, 0, 0}, {0, 0, 0}, WHITE);
  Matrix handR = MatrixMultiply(local({0, -0.28f, 0}, {0, 0, 0}), elbRM);
  drawAt(hand_, faceTex_, handR, {0, 0, 0}, {0, 0, 0}, WHITE);
  if (guard) {
    float riflePitch = aim > 0 ? -80.0f : -8.0f;
    float rifleYaw = aim > 0 ? 0.0f : -28.0f;
    drawAt(rifle_, Texture2D{}, handR, {0.02f, -0.02f, 0.06f}, {riflePitch, rifleYaw, 0}, WHITE);
  } else if (aim > 0) {
    drawAt(pistol_, Texture2D{}, handR, {0.01f, -0.02f, 0.03f}, {-80.0f, 0, 0}, WHITE);
  }

  float thighL = crawl > 0 ? 75.0f + swing * 14.0f : swing * legAmp + crouch * 42.0f;
  float thighR = crawl > 0 ? 75.0f + swing2 * 14.0f : swing2 * legAmp + crouch * 42.0f;
  float kneeL = crouch * 40.0f + std::max(0.0f, -swing) * knee;
  float kneeR = crouch * 40.0f + std::max(0.0f, -swing2) * knee;

  Matrix hipL = MatrixMultiply(local({-0.09f, -0.02f, 0}, {thighL, 0, 0}), pelvis);
  drawAt(thigh_, suitTex_, hipL, {0, 0, 0}, {0, 0, 0}, WHITE);
  Matrix kneeLM = MatrixMultiply(local({0, -0.40f, 0}, {-kneeL, 0, 0}), hipL);
  drawAt(joint_, suitTex_, kneeLM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(shin_, suitTex_, kneeLM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(boot_, gearTex_, kneeLM, {0, -0.38f, 0}, {0, 0, 0}, WHITE);

  Matrix hipR = MatrixMultiply(local({0.09f, -0.02f, 0}, {thighR, 0, 0}), pelvis);
  drawAt(thigh_, suitTex_, hipR, {0, 0, 0}, {0, 0, 0}, WHITE);
  Matrix kneeRM = MatrixMultiply(local({0, -0.40f, 0}, {-kneeR, 0, 0}), hipR);
  drawAt(joint_, suitTex_, kneeRM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(shin_, suitTex_, kneeRM, {0, 0, 0}, {0, 0, 0}, WHITE);
  drawAt(boot_, gearTex_, kneeRM, {0, -0.38f, 0}, {0, 0, 0}, WHITE);
}

}  // namespace eng
