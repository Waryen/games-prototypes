// 3D presentation: world, actors, items, particles.
#include <algorithm>

#include "game.hpp"

using namespace eng;

void Game::spawnImpact(Vector3 p, Vector3 n, bool blood) {
  for (int i = 0; i < (blood ? 7 : 9); i++) {
    Vector3 v{rng_.range(-1, 1), rng_.range(0, 1.4f), rng_.range(-1, 1)};
    v = v + n * 1.2f;
    if (blood) parts_.push_back({p, v * 0.9f, 0.45f, 0.45f, 0.07f, 0.02f, 7, {150, 16, 14, 255}, a_.spark, Blend::Alpha});
    else parts_.push_back({p, v * 1.9f, 0.28f, 0.28f, 0.045f, 0, 6, {255, 214, 130, 255}, a_.spark, Blend::Additive});
  }
  if (!blood) parts_.push_back({p, n * 0.4f, 0.5f, 0.5f, 0.18f, 0.9f, 0, {170, 170, 166, 130}, a_.smoke, Blend::Alpha});
}

void Game::stepFx(float dt) {
  for (Particle& q : parts_) {
    q.life -= dt;
    q.vel.y -= q.gravity * dt;
    q.pos = q.pos + q.vel * dt;
    q.size += q.grow * dt;
    if (q.gravity > 0 && q.pos.y < p_.pos.y + 0.03f && q.vel.y < 0) q.vel = {0, 0, 0}, q.pos.y = p_.pos.y + 0.03f;
  }
  parts_.erase(std::remove_if(parts_.begin(), parts_.end(), [](const Particle& q) { return q.life <= 0; }), parts_.end());
  for (Tracer& t : tracers_) t.life -= dt;
  tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.life <= 0; }), tracers_.end());
}

void Game::drawWorld() {
  Camera3D cam = rig_.camera();
  Atmosphere atmo;
  CutPlane cut;
  Vector3 focus = p_.pos;
  const bool title = mode_ == Mode::Title;

  if (title) {
    // Slow travelling through the plant behind the logo.
    float t = time_ * 0.06f;
    cam.position = {30.5f + 9 * std::sin(t), 3.6f + 0.6f * std::sin(t * 1.7f), 39.5f};
    cam.target = {30.0f - 5 * std::sin(t * 0.8f), 1.4f, 28};
    cam.up = {0, 1, 0};
    cam.fovy = 50;
    cam.projection = CAMERA_PERSPECTIVE;
    focus = cam.target;
  }

  int room = w_.roomAt(p_.pos);
  const RoomStyle& st = w_.style(std::max(room, 0));
  atmo.ambient = st.ambient * 1.5f;
  const bool vent = w_.inVent(p_.pos) && !title && mode_ != Mode::Intro;
  float above = cam.position.y - focus.y;
  cut.amount = title || mode_ == Mode::Intro ? 0 : smooth(3.2f, 6.0f, above);
  cut.southZ = cutSouth_;
  cut.low = focus.y + cutLow_;
  if (cut.amount > 0.5f) {
    atmo.fogNear = 13;
    atmo.fogFar = 30;
    atmo.fogColor = {0.012f, 0.022f, 0.028f};
    atmo.clear = {3, 6, 8, 255};
  } else {
    atmo.fogNear = vent ? 1.5f : 5;
    atmo.fogFar = vent ? 9.0f : 30;
    atmo.fogColor = vent ? Vector3{0.01f, 0.015f, 0.02f} : Vector3{0.030f, 0.048f, 0.055f};
    atmo.clear = {7, 12, 14, 255};
  }

  // Alarm beacons.
  if (phase_ == Phase::Alert && !title) {
    float k = std::pow(0.5f + 0.5f * std::sin(time_ * 7.0f), 2.0f);
    r_.addFlash({focus + Vector3{3.5f * std::sin(time_ * 3.5f), 3.2f, 3.5f * std::cos(time_ * 3.5f)}, {1.7f * k, 0.18f * k, 0.12f * k}, 12});
  }
  // The charge blinks.
  float bk = std::fmod(time_, 1.0f) < 0.14f ? 1.0f : 0.0f;
  if (distXZ(w_.bomb, focus) < 16 && mode_ != Mode::Win && mode_ != Mode::Stats) r_.addFlash({w_.bomb + Vector3{-0.25f, 1.1f, 0.7f}, {1.4f * bk, 0.2f * bk, 0.1f * bk}, 4});

  r_.beginScene(cam, focus, cut, atmo);
  w_.draw(r_, cam, time_);
  if (!title) {
    drawItems();
    drawActors();
  }
  if (bk > 0 && distXZ(w_.bomb, focus) < 16) r_.sprite(a_.glow, w_.bomb + Vector3{-0.25f, 1.15f, 0.42f}, {1.1f, 1.1f}, {255, 60, 30, 230}, Blend::Additive);

  for (const Particle& q : parts_) {
    Color c = q.color;
    c.a = (unsigned char)(c.a * saturate(q.life / q.maxLife * 1.5f));
    r_.sprite(q.tex, q.pos, {q.size, q.size}, c, q.blend);
  }
  for (const Tracer& t : tracers_) r_.line(t.a, t.b, 0.035f, {255, 236, 170, 190}, Blend::Additive);
  r_.endScene();
}

void Game::drawActors() {
  auto shadow = [&](Vector3 p, float size) {
    Vector3 q[4] = {p + Vector3{-size, 0.025f, size}, p + Vector3{size, 0.025f, size}, p + Vector3{size, 0.025f, -size}, p + Vector3{-size, 0.025f, -size}};
    Color c[4] = {BLACK, BLACK, BLACK, BLACK};
    r_.quad(a_.blob, q, c, Blend::Alpha);
  };
  const bool vent = w_.inVent(p_.pos);
  const bool hidden = (p_.firstPerson || vent) && mode_ == Mode::Play;
  DrawParams dp;

  if (!hidden) {
    r_.lightObject(p_.pos + Vector3{0, 1.1f, 0}, 2.0f);
    shadow(p_.pos, p_.stance == Stance::Prone ? 0.75f : 0.52f);
    if (p_.boxOn) {
      float bob = p_.speed > 0.1f ? 0.07f + 0.04f * std::fabs(std::sin(time_ * 9)) : 0;
      float tilt = p_.speed > 0.1f ? 0.04f * std::sin(time_ * 9) : 0;
      r_.draw(boxMesh_, a_.cardboard, MatrixMultiply(MatrixMultiply(MatrixRotateZ(tilt), MatrixRotateY(p_.yaw)), MatrixTranslate(p_.pos.x, p_.pos.y + bob, p_.pos.z)), dp);
    } else {
      if (p_.hurt > 0 && std::fmod(p_.hurt, 0.1f) > 0.05f) dp.tint = {255, 120, 110, 255};
      p_.anim.draw(r_, agentModel_, p_.aim > 0 ? Hold::Pistol : Hold::None, p_.suppressor, dp);
    }
  } else if (!vent && p_.aim > 0) {
    // First person: show the pistol in front of the camera.
    Camera3D cam = rig_.camera();
    Vector3 f = Vector3Normalize(cam.target - cam.position), rt = Vector3Normalize(Vector3CrossProduct(f, cam.up));
    Vector3 up = Vector3CrossProduct(rt, f);
    float kick = std::max(0.0f, p_.cooldown - 0.2f) * 0.4f;
    Vector3 at = cam.position + f * (0.50f - kick * 0.4f) + rt * 0.10f - up * (0.150f - kick * 0.4f);
    Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(-p_.fpPitch - kick), MatrixRotateY(p_.fpYaw)), MatrixTranslate(at.x, at.y, at.z));
    r_.lightObject(p_.pos + Vector3{0, 1.1f, 0}, 2.0f);
    r_.draw(agentModel_.pistol(), agentModel_.texture(), m, dp);
    // Both hands on the grip: the forearms hang from the weapon.
    for (int side = 0; side < 2; side++) {
      Matrix grip = MatrixMultiply(MatrixRotateX(88 * DEG2RAD), MatrixTranslate(0, -0.31f, 0.035f));
      Matrix arm = MatrixMultiply(MatrixInvert(grip), MatrixMultiply(MatrixRotateX(-0.32f), MatrixRotateY(side ? 0.28f : -0.75f)));
      arm = MatrixMultiply(arm, MatrixMultiply(MatrixTranslate(side ? 0 : 0.012f, side ? 0 : -0.02f, side ? 0 : 0.01f), m));
      r_.draw(agentModel_.bone(side ? BoneForearmR : BoneForearmL), agentModel_.texture(), arm, dp);
    }
    if (p_.suppressor) r_.draw(agentModel_.suppressor(), agentModel_.texture(), m, dp);
  }

  Camera3D cam = rig_.camera();
  for (const Guard& g : guards_) {
    if (distXZ(g.pos, p_.pos) > 24 && distXZ(g.pos, cam.position) > 24) continue;
    DrawParams gp;
    if (g.state == GuardState::Dead) {
      if (g.stateTime > 9) continue;  // bodies flicker away, as they do in this kind of world
      if (g.stateTime > 7.2f && std::fmod(g.stateTime * 12, 2.0f) < 1) continue;
    }
    r_.lightObject(g.pos + Vector3{0, 1.1f, 0}, 2.0f);
    shadow(g.pos, g.state == GuardState::Dead ? 0.8f : 0.52f);
    bool elite = g.spawn < 0 || g.name.rfind("bomb", 0) == 0;
    g.anim.draw(r_, elite ? eliteModel_ : guardModel_, g.active() ? Hold::Rifle : Hold::None, false, gp);
  }

  for (const SecurityCam& c : cams_) {
    Vector3 q = c.spawn.pos;
    if (distXZ(q, p_.pos) > 20) continue;
    r_.lightObject(q);
    DrawParams cp;
    float wy = c.spawn.yaw;
    r_.draw(camArm_, a_.metal, MatrixMultiply(MatrixRotateY(wy), MatrixTranslate(q.x, q.y, q.z)), cp);
    float pitch = c.alive ? 0.42f : 0.95f;
    r_.draw(camMesh_, a_.metal, MatrixMultiply(MatrixMultiply(MatrixRotateX(pitch), MatrixRotateY(c.yaw)), MatrixTranslate(q.x, q.y, q.z)), cp);
    if (c.alive) {
      Vector3 tip = q + yawDir(c.yaw) * 0.3f + Vector3{0, -0.16f, 0};
      bool on = c.sees || std::fmod(time_, 1.2f) < 0.6f;
      if (on) r_.sprite(a_.glow, tip, {0.34f, 0.34f}, c.sees ? Color{255, 50, 30, 255} : Color{255, 90, 60, 160}, Blend::Additive);
      // faint scanning beam
      Vector3 d = yawDir(c.yaw);
      float L = 6.5f;
      Vector3 s{d.z, 0, -d.x};
      Vector3 a = tip, b = Vector3{q.x + d.x * L, 0.05f, q.z + d.z * L};
      Vector3 pq[4] = {b - s * 1.9f, b + s * 1.9f, a + s * 0.02f, a - s * 0.02f};
      Color c0 = c.sees ? Color{255, 60, 40, 46} : Color{255, 110, 80, 24}, c1 = c0;
      c0.a = 4;
      Color cc[4] = {c0, c0, c1, c1};
      r_.quad({}, pq, cc, Blend::Additive);
    } else if (std::fmod(time_, 1.7f) < 0.08f) r_.sprite(a_.flash, q, {0.5f, 0.5f}, {160, 200, 255, 255}, Blend::Additive);
  }
}

void Game::drawItems() {
  for (const Item& i : items_) {
    if (i.taken || distXZ(i.pos, p_.pos) > 22) continue;
    if (i.life > 0 && i.life < 4 && std::fmod(time_, 0.2f) < 0.1f) continue;
    DrawParams dp;
    Vector3 p = i.pos + Vector3{0, 0.28f + 0.05f * std::sin(time_ * 2.6f + i.pos.x), 0};
    r_.lightObject(p, 2.0f);
    Texture2D t = i.type == ItemType::Box ? a_.cardboard : i.type == ItemType::Ammo || i.type == ItemType::Ration ? a_.gate : a_.metal;
    dp.tint = {255, 255, 255, 255};
    r_.draw(itemMesh_[(int)i.type], t, MatrixMultiply(MatrixRotateY(time_ * 1.8f), MatrixTranslate(p.x, p.y, p.z)), dp);
    r_.sprite(a_.glow, p + Vector3{0, 0.1f, 0}, {1.0f, 0.8f}, i.type == ItemType::Card ? Color{255, 120, 90, 90} : Color{150, 230, 190, 70}, Blend::Additive);
  }
}
