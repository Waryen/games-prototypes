#include "engine/engine.hpp"

#include "raymath.h"

namespace eng {

void CharacterRig::build(const CharacterPalette& pal) {
  pal_ = pal;
  torso_ = makeBox(0.54f, 0.62f, 0.34f, pal.suit);
  pelvis_ = makeBox(0.48f, 0.24f, 0.30f, pal.suit);
  head_ = makeBox(0.34f, 0.34f, 0.34f, pal.skin);
  hair_ = makeBox(0.36f, 0.12f, 0.36f, pal.accent);
  arm_ = makeBox(0.18f, 0.36f, 0.18f, pal.suit);
  forearm_ = makeBox(0.16f, 0.32f, 0.16f, pal.skin);
  thigh_ = makeBox(0.20f, 0.40f, 0.20f, pal.suit);
  shin_ = makeBox(0.18f, 0.36f, 0.18f, pal.suit);
  boot_ = makeBox(0.22f, 0.14f, 0.30f, pal.boot);
  suitTex_ = makeCamoTex(32, pal.suit, pal.vest, 17);
}

void CharacterRig::unload() {
  UnloadMesh(torso_);
  UnloadMesh(pelvis_);
  UnloadMesh(head_);
  UnloadMesh(hair_);
  UnloadMesh(arm_);
  UnloadMesh(forearm_);
  UnloadMesh(thigh_);
  UnloadMesh(shin_);
  UnloadMesh(boot_);
  UnloadTexture(suitTex_);
}

void CharacterRig::update(float dt, AnimState state, float moveSpeed) {
  state_ = state;
  time_ += dt * (0.8f + moveSpeed * 0.35f);
  if (state == AnimState::Shoot) shootT_ = 0.18f;
  if (state == AnimState::Hit) hitT_ = 0.22f;
  if (shootT_ > 0) shootT_ -= dt;
  if (hitT_ > 0) hitT_ -= dt;
  if (state == AnimState::Death) deathT_ = clampf(deathT_ + dt * 1.6f, 0.0f, 1.0f);
  else deathT_ = 0;
  if (state == AnimState::Crawl) height_ = 0.48f;
  else if (state == AnimState::Crouch) height_ = 1.12f;
  else height_ = 1.72f;
}

static Matrix bone(Vector3 pos, Vector3 rotDeg) {
  Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
  Matrix r = MatrixRotateXYZ(Vector3{rotDeg.x * DEG2RAD, rotDeg.y * DEG2RAD, rotDeg.z * DEG2RAD});
  return MatrixMultiply(r, t);
}

void CharacterRig::draw(Renderer& renderer, Vector3 feet, float yaw, bool visible, float scale) {
  if (!visible) return;
  float swing = std::sin(time_ * 8.0f);
  float swing2 = std::sin(time_ * 8.0f + PI_F);
  float bob = 0;
  float crouch = 0;
  float crawl = 0;
  float armAim = 0;
  float legAmp = 18.0f;
  if (state_ == AnimState::Walk) {
    bob = std::fabs(swing) * 0.03f;
    legAmp = 22.0f;
  } else if (state_ == AnimState::Run) {
    bob = std::fabs(swing) * 0.05f;
    legAmp = 32.0f;
  } else if (state_ == AnimState::Crouch) {
    crouch = 1;
    legAmp = 12.0f;
  } else if (state_ == AnimState::Crawl) {
    crawl = 1;
    crouch = 1;
    legAmp = 10.0f;
  } else if (state_ == AnimState::Aim || state_ == AnimState::Shoot || shootT_ > 0) {
    armAim = 1;
    swing = swing2 = 0;
  } else if (state_ == AnimState::Idle) {
    swing = std::sin(time_ * 2.0f) * 0.15f;
    swing2 = -swing;
    legAmp = 4.0f;
  }
  if (hitT_ > 0) bob -= 0.04f;

  Matrix root = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(feet.x, feet.y, feet.z));
  (void)scale;
  if (deathT_ > 0) {
    Matrix fall = MatrixRotateX(deathT_ * 1.45f);
    root = MatrixMultiply(fall, root);
  }
  if (crawl > 0) {
    Matrix prone = MatrixRotateX(-1.15f);
    Matrix lift = MatrixTranslate(0, 0.22f, 0.15f);
    root = MatrixMultiply(MatrixMultiply(prone, lift), root);
  }

  float hipY = crawl > 0 ? 0.28f : (crouch > 0 ? 0.52f : 0.92f + bob);
  float torsoY = hipY + (crouch > 0 ? 0.28f : 0.38f);
  float headY = torsoY + (crouch > 0 ? 0.32f : 0.42f);

  auto drawPart = [&](Mesh mesh, Texture2D tex, Matrix local, Color tint) {
    renderer.drawMeshXform(mesh, tex, MatrixMultiply(local, root), tint, false);
  };

  drawPart(pelvis_, suitTex_, bone({0, hipY, 0}, {crouch * 18.0f, 0, 0}), WHITE);
  drawPart(torso_, suitTex_, bone({0, torsoY, crouch * 0.06f}, {crouch * 22.0f + crawl * 8.0f, 0, hitT_ * 20.0f}), WHITE);
  drawPart(head_, Texture2D{}, bone({0, headY, crouch * 0.08f}, {crouch * 10.0f, 0, 0}), WHITE);
  drawPart(hair_, Texture2D{}, bone({0, headY + 0.14f, crouch * 0.08f}, {0, 0, 0}), WHITE);

  float armPitchL = armAim > 0 ? -80.0f : swing * 28.0f;
  float armPitchR = armAim > 0 ? -86.0f - (shootT_ > 0 ? 8.0f : 0) : swing2 * 28.0f;
  if (crawl > 0) {
    armPitchL = 40.0f + swing * 18.0f;
    armPitchR = 40.0f + swing2 * 18.0f;
  }
  drawPart(arm_, suitTex_, bone({-0.28f, torsoY + 0.08f, 0}, {armPitchL, 0, 8}), WHITE);
  drawPart(forearm_, Texture2D{}, bone({-0.28f, torsoY - 0.16f, armAim * 0.12f}, {armPitchL * 0.6f, 0, 6}), WHITE);
  drawPart(arm_, suitTex_, bone({0.28f, torsoY + 0.08f, 0}, {armPitchR, 0, -8}), WHITE);
  drawPart(forearm_, Texture2D{}, bone({0.30f, torsoY - 0.16f, armAim * 0.18f}, {armPitchR * 0.6f, 0, -6}), WHITE);

  float thighL = crawl > 0 ? 70.0f + swing * 12.0f : swing * legAmp + crouch * 35.0f;
  float thighR = crawl > 0 ? 70.0f + swing2 * 12.0f : swing2 * legAmp + crouch * 35.0f;
  drawPart(thigh_, suitTex_, bone({-0.11f, hipY - 0.22f, crouch * 0.04f}, {thighL, 0, 0}), WHITE);
  drawPart(shin_, suitTex_, bone({-0.11f, hipY - 0.50f, 0.02f}, {thighL * 0.35f - crouch * 20.0f, 0, 0}), WHITE);
  drawPart(boot_, Texture2D{}, bone({-0.11f, 0.06f + (crawl > 0 ? 0.1f : 0), 0.04f}, {0, 0, 0}), WHITE);
  drawPart(thigh_, suitTex_, bone({0.11f, hipY - 0.22f, crouch * 0.04f}, {thighR, 0, 0}), WHITE);
  drawPart(shin_, suitTex_, bone({0.11f, hipY - 0.50f, 0.02f}, {thighR * 0.35f - crouch * 20.0f, 0, 0}), WHITE);
  drawPart(boot_, Texture2D{}, bone({0.11f, 0.06f + (crawl > 0 ? 0.1f : 0), 0.04f}, {0, 0, 0}), WHITE);
}

}  // namespace eng
