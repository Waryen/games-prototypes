// The agent: stances, wall hugging, shooting, interactions, items and camera choice.
#include <algorithm>

#include "game.hpp"

using namespace eng;

namespace {
constexpr float kRadius = 0.30f;
constexpr float kRun = 5.0f, kWalk = 2.0f, kCrawl = 1.15f, kWallSpeed = 1.5f, kBoxSpeed = 1.3f;
constexpr float kDisarmTime = 5.0f, kChokeTime = 1.5f;
}  // namespace

Vector3 Game::playerEye() const {
  float h = p_.stance == Stance::Stand ? 1.60f : p_.stance == Stance::Crouch ? 1.02f : 0.36f;
  return p_.pos + Vector3{0, h, 0} + yawDir(p_.firstPerson ? p_.fpYaw : p_.yaw) * (p_.stance == Stance::Prone ? 0.25f : 0.08f);
}

void Game::stepPlayer(float dt) {
  Player& p = p_;
  p.cooldown -= dt;
  p.aim -= dt;
  p.knock -= dt;
  p.hurt -= dt;
  pain_ = std::max(0.0f, pain_ - dt * 1.5f);
  shownHealth_ = approach(shownHealth_, p.health, dt * 30);

  const bool vent = w_.inVent(p.pos);
  const bool busy = p.choke > 0 || p.disarming;

  if (!busy) {
    // --- stance
    if (input_.pressed(ActCrouch) && !p.boxOn) {
      p.wall = false;
      if (p.stance == Stance::Stand) p.stance = Stance::Crouch;
      else if (!w_.col.blocked(p.pos + Vector3{0, 0.1f, 0}, kRadius - 0.03f, 1.6f)) p.stance = Stance::Stand;
      else notice("PAS ASSEZ DE PLACE", 1.2f);
      snd_.play(Sfx::StepCrawl, 0.7f);
    }
    // --- first person view
    if (input_.pressed(ActView)) {
      p.firstPerson = !p.firstPerson;
      p.fpYaw = p.yaw;
      p.fpPitch = 0;
      if (p.wall) p.fpYaw = yawOf(p.wallNormal.x, p.wallNormal.z);
      input_.lookDelta();
    }
    if (input_.pressed(ActBox)) {
      if (!p.hasBox) notice("PAS D'ÉQUIPEMENT", 1.2f);
      else if (!vent && p.stance != Stance::Prone) {
        p.boxOn = !p.boxOn;
        p.stance = Stance::Stand;
        p.wall = false;
        snd_.play(Sfx::Box);
      }
    }
    if (input_.pressed(ActRation)) {
      if (p.rations <= 0) notice("PLUS DE RATION", 1.2f);
      else if (p.health >= 100) notice("SANTÉ AU MAXIMUM", 1.2f);
      else {
        p.rations--;
        p.health = std::min(100.0f, p.health + 50);
        stats_.rations++;
        snd_.play(Sfx::Eat);
        notice("RATION +50");
      }
    }
    movePlayer(dt);
    // --- knock on a wall
    if (input_.pressed(ActKnock) && p.knock <= 0 && p.stance != Stance::Prone && !p.boxOn) {
      bool near = p.wall;
      for (int i = 0; i < 8 && !near; i++) {
        Vector3 a = p.pos + Vector3{0, 1.0f, 0};
        near = w_.col.raycast(a, a + yawDir(i * kPi / 4) * 0.85f, SolidMove | SolidSight).hit;
      }
      if (near) {
        p.knock = 0.55f;
        snd_.play(Sfx::Knock);
        noise(p.pos, 10.0f);
      } else notice("AUCUN MUR À PORTÉE", 1.2f);
    }
    if (input_.pressed(ActFire) && !p.boxOn && p.knock <= 0) fire();
  }
  stepInteract(dt);

  // --- animation
  AnimInput in;
  in.hold = p.aim > 0 ? Hold::Pistol : Hold::None;
  in.aiming = p.aim > 0;
  in.speed = p.speed;
  in.side = p.wallSide;
  if (p.firstPerson) in.aimPitch = p.fpPitch;
  if (p.choke > 0) in.anim = Anim::Choke;
  else if (p.disarming) in.anim = Anim::Use;
  else if (p.knock > 0) in.anim = Anim::Knock;
  else if (p.wall) in.anim = p.speed > 0.1f ? Anim::WallMove : Anim::WallIdle;
  else if (p.stance == Stance::Prone) in.anim = p.speed > 0.1f ? Anim::Crawl : Anim::CrawlIdle;
  else if (p.stance == Stance::Crouch) in.anim = Anim::Crouch;
  else if (p.speed > 3.2f) in.anim = Anim::Run;
  else if (p.speed > 0.15f) in.anim = Anim::Walk;
  p.anim.update(in, dt);
  p.anim.solve(p.pos, p.yaw);

  // --- footsteps
  if (p.anim.stepped() && p.speed > 0.3f && !p.wall) {
    bool metal = w_.col.floorAt(p.pos.x, p.pos.z, p.pos.y + 0.3f).material == SurfMetal;
    bool running = p.speed > 3.2f;
    if (p.stance == Stance::Prone) snd_.play(Sfx::StepCrawl, 0.5f);
    else snd_.play(metal ? Sfx::StepMetal : Sfx::StepSoft, running ? 0.9f : 0.35f, 0, rng_.range(0.92f, 1.08f));
    float radius = running ? (metal ? 8.5f : 5.0f) : 0.0f;  // sneaking is silent
    // A press slamming nearby covers footsteps.
    for (const Press& pr : w_.presses)
      if (pr.head > 0.9f && distXZ(pr.pos, p.pos) < 6) radius *= 0.4f;
    if (radius > 0) noise(p.pos, radius);
  }
}

void Game::tryWall(float dt, Vector3 wish) {
  Player& p = p_;
  float len = Vector3Length(wish);
  bool contact = false;
  if (len > 0.3f && p.stance == Stance::Stand && !p.boxOn) {
    Vector3 dir = wish * (1 / len);
    Vector3 lo = p.pos + Vector3{0, 0.7f, 0}, hi = p.pos + Vector3{0, 1.45f, 0};
    RayHit a = w_.col.raycast(lo, lo + dir * (kRadius + 0.16f), SolidSight), b = w_.col.raycast(hi, hi + dir * (kRadius + 0.16f), SolidSight);
    if (a.hit && b.hit && -Vector3DotProduct(a.normal, dir) > 0.8f && !(w_.col.solid(a.solid).flags & SolidDoor)) {
      contact = true;
      p.wallPush += dt;
      if (p.wallPush > 0.16f) {
        p.wall = true;
        p.wallNormal = a.normal;
        p.corner = false;
        p.wallPush = 0;
        if (std::fabs(a.normal.x) > 0.5f) p.pos.x = a.point.x + a.normal.x * (kRadius + 0.01f);
        else p.pos.z = a.point.z + a.normal.z * (kRadius + 0.01f);
      }
    }
  }
  if (!contact) p.wallPush = 0;
}

void Game::movePlayer(float dt) {
  Player& p = p_;
  Vector2 mv = input_.move(ActUp, ActDown, ActLeft, ActRight);
  Vector3 wish{mv.x, 0, mv.y};
  float mag = Vector3Length(wish);
  const bool vent = w_.inVent(p.pos);
  Vector2 look = input_.lookDelta();
  float target = 0;
  Vector3 delta{};

  // The controls change at both ends of a duct. A key held through the change keeps the
  // agent going straight until it is released.
  if (vent != p.inDuct) p.inDuct = vent, p.carry = mag > 0.3f;
  if (mag <= 0.3f) p.carry = false;
  if (p.carry) {
    if (vent) mv = {0, -1};
    else wish = yawDir(p.yaw) * mag;
  }

  if (vent) {
    // Ducts are seen through the agent's eyes: forward / backward and turn.
    p.stance = Stance::Prone;
    p.firstPerson = false;
    p.yaw = wrapAngle(p.yaw - mv.x * 2.4f * dt - look.x);
    target = -mv.y * kCrawl;
    delta = yawDir(p.yaw) * (target * dt);
    p.speed = std::fabs(target);
  } else if (p.firstPerson) {
    p.fpYaw = wrapAngle(p.fpYaw - mv.x * 2.1f * dt - look.x);
    p.fpPitch = clampf(p.fpPitch - mv.y * 1.5f * dt - look.y, -1.1f, 1.1f);
    if (!p.wall) p.yaw = p.fpYaw;
    p.speed = 0;
  } else if (p.wall) {
    Vector3 n = p.wallNormal, t{n.z, 0, -n.x};
    float away = Vector3DotProduct(wish, n), along = Vector3DotProduct(wish, t);
    p.yaw = turnTowards(p.yaw, yawOf(n.x, n.z), 14 * dt);
    if (away > 0.55f) {
      p.wall = false;
      p.speed = 0;
      return;
    }
    p.speed = 0;
    if (std::fabs(along) > 0.35f) {
      float s = along > 0 ? 1.0f : -1.0f;
      p.wallSide = s;
      // Stop at the edge of the cover and peek.
      Vector3 probe = p.pos + Vector3{0, 1.0f, 0} + t * (s * 0.42f);
      p.corner = !w_.col.raycast(probe, probe - n * 0.75f, SolidSight).hit;
      if (!p.corner) {
        Vector3 before = p.pos;
        p.pos = w_.col.move(p.pos, t * (s * kWallSpeed * dt), kRadius, p.height());
        p.speed = distXZ(before, p.pos) / dt;
      }
    }
    return;
  } else {
    bool canMove = p.knock <= 0;
    if (p.stance == Stance::Crouch && mag > 0.3f) p.stance = Stance::Prone;  // moving while crouched: crawl
    float top = p.stance == Stance::Prone ? kCrawl : p.boxOn ? kBoxSpeed : input_.down(ActWalk) || p.aim > 0.15f ? kWalk : kRun;
    target = canMove ? mag * top : 0;
    p.speed = approach(p.speed, target, dt * (target > p.speed ? 30.0f : 42.0f));
    if (mag > 0.1f && canMove) {
      float turn = p.stance == Stance::Prone ? 4.5f : 15.0f;
      float want = yawOf(wish.x, wish.z);
      p.yaw = turnTowards(p.yaw, want, turn * dt);
      // While turning sharply the body does not slide sideways.
      float align = std::max(0.0f, std::cos(wrapAngle(want - p.yaw)));
      delta = (p.stance == Stance::Prone ? yawDir(p.yaw) : Vector3Normalize(wish)) * (p.speed * align * dt);
    } else delta = yawDir(p.yaw) * (p.speed * dt);
    if (!vent) tryWall(dt, wish);
  }

  Vector3 before = p.pos;
  p.pos = w_.col.move(p.pos, delta, kRadius, p.height());
  // Guards are solid.
  for (const Guard& g : guards_) {
    if (!g.active() || std::fabs(g.pos.y - p.pos.y) > 1.5f) continue;
    float d = distXZ(g.pos, p.pos);
    if (d < 0.55f && d > 0.01f) {
      Vector3 push{(p.pos.x - g.pos.x) / d * (0.55f - d), 0, (p.pos.z - g.pos.z) / d * (0.55f - d)};
      p.pos = w_.col.move(p.pos, push, kRadius, p.height());
    }
  }
  float y = w_.col.floorAt(p.pos.x, p.pos.z, p.pos.y + 0.45f).y;
  p.pos.y = y > p.pos.y ? std::min(y, p.pos.y + 6 * dt) : std::max(y, p.pos.y - 7 * dt);
  float real = distXZ(before, p.pos) / dt;
  if (real < p.speed * 0.5f) p.speed = real;  // blocked by a wall: no running on the spot
}

int Game::chokeCandidate() const {
  if (p_.stance != Stance::Stand || p_.boxOn || w_.inVent(p_.pos)) return -1;
  for (size_t i = 0; i < guards_.size(); i++) {
    const Guard& g = guards_[i];
    if (!g.active() || g.state == GuardState::Attack || std::fabs(g.pos.y - p_.pos.y) > 0.6f) continue;
    float d = distXZ(g.pos, p_.pos);
    if (d > 1.15f) continue;
    float toGuard = yawTo(p_.pos, g.pos);
    if (std::fabs(wrapAngle(toGuard - g.yaw)) < 1.15f && std::fabs(wrapAngle(toGuard - p_.yaw)) < 1.3f) return (int)i;
  }
  return -1;
}

void Game::stepInteract(float dt) {
  Player& p = p_;
  // --- silent takedown from behind
  if (p.choke > 0) {
    Guard& g = guards_[p.chokeTarget];
    p.choke -= dt;
    p.speed = 0;
    g.yaw = p.yaw;
    g.pos = p.pos + yawDir(p.yaw) * 0.34f;
    if (p.choke <= 0) {
      p.chokeTarget = -1;
      killGuard(g, false);
      snd_.play(Sfx::Thud);
    }
    return;
  }
  if (input_.pressed(ActUse) && !p.disarming) {
    int i = chokeCandidate();
    if (i >= 0) {
      p.choke = kChokeTime;
      p.chokeTarget = i;
      p.wall = p.firstPerson = false;
      p.yaw = guards_[i].yaw;
      setState(guards_[i], GuardState::Choked);
      snd_.play(Sfx::Choke);
      return;
    }
  }
  // --- bomb
  float d = distXZ(p.pos, w_.bomb);
  bool near = d < 1.95f && p.pos.y < 0.6f;
  if (near && input_.down(ActUse)) {
    if (!p.disarming) {
      p.disarming = true;
      p.wall = p.firstPerson = p.boxOn = false;
      p.stance = Stance::Stand;
    }
    p.speed = 0;
    p.yaw = turnTowards(p.yaw, yawTo(p.pos, w_.bomb), 9 * dt);
    float before = p.disarm;
    p.disarm = std::min(1.0f, p.disarm + dt / kDisarmTime);
    if ((int)(before * 20) != (int)(p.disarm * 20)) snd_.play(Sfx::Tick);
    if (p.disarm >= 1) win();
  } else {
    p.disarming = false;
    p.disarm = std::max(0.0f, p.disarm - dt * 0.25f);
    if (near) notice(std::string("MAINTENIR ") + useKey() + " : DÉSAMORCER", 0.2f);
    else if (chokeCandidate() >= 0) notice(std::string(useKey()) + " : ÉTRANGLER", 0.2f);
  }
  // --- card reader
  for (Door& dr : w_.doors) {
    if (!dr.locked || distXZ(dr.pos, p.pos) > 2.2f || p.pos.y > 1.5f) continue;
    if (p.card) {
      dr.locked = false;
      snd_.play(Sfx::MenuOk);
      notice("CARTE NIV.1 ACCEPTÉE");
    } else if (noticeTime_ <= 0) {
      snd_.play(Sfx::Denied, 0.7f);
      notice("CARTE NIV.1 REQUISE", 2.5f);
    }
  }
}

void Game::fire() {
  Player& p = p_;
  if (p.cooldown > 0) return;
  if (p.ammo <= 0) {
    snd_.play(Sfx::Empty);
    p.cooldown = 0.25f;
    notice("PLUS DE MUNITIONS", 1.2f);
    return;
  }
  if (p.wall) {
    p.wall = false;
    p.yaw = yawOf(p.wallNormal.x, p.wallNormal.z);
  }
  p.ammo--;
  p.cooldown = 0.32f;
  stats_.shots++;

  Vector3 from = playerEye(), dir;
  Guard* target = nullptr;
  if (p.firstPerson || w_.inVent(p.pos)) {
    float yaw = p.firstPerson ? p.fpYaw : p.yaw, pitch = p.firstPerson ? p.fpPitch : 0;
    dir = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
  } else {
    // Auto-aim on the best guard in front.
    float best = 1e9f;
    for (Guard& g : guards_) {
      if (!g.active()) continue;
      float d = distXZ(g.pos, p.pos), a = std::fabs(wrapAngle(yawTo(p.pos, g.pos) - p.yaw));
      if (d > 20 || a > (d < 3 ? 1.0f : 0.6f) || std::fabs(g.pos.y - p.pos.y) > 3.5f) continue;
      if (!w_.col.clear(from, g.pos + Vector3{0, 1.2f, 0}, SolidShot)) continue;
      float score = d + a * 9;
      if (score < best) best = score, target = &g;
    }
    Vector3 at = target ? target->pos + Vector3{0, 1.2f, 0} : from + yawDir(p.yaw) * 10;
    dir = Vector3Normalize(at - from);
    if (target) p.yaw = yawTo(p.pos, target->pos);
  }
  p.aim = 0.7f;
  p.anim.recoil();

  RayHit wall = w_.col.raycast(from, from + dir * 40, SolidShot);
  float reach = wall.hit ? wall.t * 40 : 40;
  Guard* victim = nullptr;
  bool head = false;
  for (Guard& g : guards_) {
    if (!g.active()) continue;
    Vector3 rel = g.pos - from;
    float along = rel.x * dir.x + rel.z * dir.z, flat = std::sqrt(dir.x * dir.x + dir.z * dir.z);
    if (flat < 0.05f) continue;
    float t = along / (flat * flat);
    if (t < 0 || t > reach) continue;
    Vector3 q = from + dir * t;
    if (distXZ(q, g.pos) > 0.34f || q.y < g.pos.y || q.y > g.pos.y + 1.85f) continue;
    reach = t;
    victim = &g;
    head = q.y > g.pos.y + 1.48f;
  }
  for (SecurityCam& c : cams_) {
    if (!c.alive) continue;
    Vector3 rel = c.spawn.pos - from;
    float t = Vector3DotProduct(rel, dir);
    if (t > 0 && t < reach + 0.4f && Vector3Distance(from + dir * t, c.spawn.pos) < 0.28f) {
      c.alive = false;
      stats_.cameras++;
      reach = t;
      victim = nullptr;
      spawnImpact(c.spawn.pos, {0, 0, 1}, false);
      snd_.playAt(Sfx::Ricochet, c.spawn.pos, p.pos, 1, 30);
      notice("CAMÉRA DÉTRUITE");
    }
  }
  p.anim.solve(p.pos, p.yaw);
  Vector3 muzzle = p.firstPerson ? from + dir * 0.75f + Vector3{-std::cos(p.fpYaw) * 0.10f, -0.11f, std::sin(p.fpYaw) * 0.10f} : from + yawDir(p.yaw) * 0.55f + Vector3{0, -0.12f, 0};
  tracers_.push_back({muzzle, from + dir * reach, 0.07f});
  parts_.push_back({muzzle, {}, 0.06f, 0.06f, p.suppressor ? 0.25f : 0.6f, 0, 0, {255, 230, 170, 255}, a_.flash, Blend::Additive});
  if (!p.suppressor) r_.addFlash({muzzle, {2.2f, 1.8f, 1.1f}, 6});
  snd_.play(p.suppressor ? Sfx::ShotSilenced : Sfx::Shot);

  if (victim) {
    stats_.hits++;
    bool unaware = victim->state != GuardState::Attack;
    victim->health -= head ? 100 : unaware ? 60 : 40;
    spawnImpact(from + dir * reach, dir * -1.0f, true);
    snd_.playAt(Sfx::Flesh, victim->pos, p.pos, 1, 25);
    victim->anim.hit();
    if (victim->health <= 0) {
      bool behind = Vector3DotProduct(yawDir(victim->yaw), dir) > 0;
      killGuard(*victim, behind);
    } else {
      victim->interest = p.pos;
      raiseAlert(p.pos, victim);
    }
  } else if (wall.hit) {
    spawnImpact(wall.point, wall.normal, false);
    snd_.playAt(Sfx::Ricochet, wall.point, p.pos, 0.6f, 25, rng_.range(0.85f, 1.2f));
  }
  noise(p.pos, p.suppressor ? 3.5f : 17.0f, !p.suppressor);
}

void Game::hurtPlayer(float dmg, Vector3 from) {
  (void)from;
  Player& p = p_;
  if (invincible_ || mode_ != Mode::Play) return;
  p.health -= dmg;
  stats_.damage += dmg;
  p.hurt = 0.3f;
  pain_ = 1;
  p.boxOn = false;
  p.anim.hit();
  rig_.shake(0.35f);
  snd_.play(Sfx::Hurt, 0.8f, 0, rng_.range(0.95f, 1.05f));
  spawnImpact(p.pos + Vector3{0, 1.1f, 0}, {0, 0.4f, 0}, true);
  if (p.choke > 0 && p.chokeTarget >= 0) {  // the grip breaks
    Guard& g = guards_[p.chokeTarget];
    p.choke = 0;
    p.chokeTarget = -1;
    setState(g, GuardState::Attack);
  }
  if (p.health <= 0) die("MORT AU COMBAT");
}

void Game::stepItems(float dt) {
  Player& p = p_;
  for (Item& i : items_) {
    if (i.taken) continue;
    if (i.life > 0 && (i.life -= dt) <= 0) {
      i.taken = true;
      continue;
    }
    if (distXZ(i.pos, p.pos) > 0.85f + (i.pos.y > 0.5f ? 0.85f : 0.0f) || std::fabs(i.pos.y - p.pos.y) > 1.2f) continue;
    switch (i.type) {
      case ItemType::Ammo:
        if (p.ammo >= 30) continue;
        p.ammo = std::min(30, p.ammo + 8);
        notice("MUNITIONS +8");
        break;
      case ItemType::Ration:
        if (p.rations >= 3) continue;
        p.rations++;
        notice("RATION");
        break;
      case ItemType::Suppressor:
        p.suppressor = true;
        notice("SILENCIEUX");
        break;
      case ItemType::Card:
        p.card = true;
        notice("CARTE D'ACCÈS NIV.1");
        radio("LÉNA", "C'est la bonne carte. La porte blindée est dans le couloir sécurisé, au nord.");
        break;
      case ItemType::Box:
        p.hasBox = true;
        notice("CARTON   (B : ENFILER)", 3.5f);
        break;
    }
    i.taken = true;
    snd_.play(Sfx::Pickup);
  }
}

void Game::stepCamera(float dt) {
  Player& p = p_;
  CameraShot s;
  float rate = 5.5f;
  const bool vent = w_.inVent(p.pos);

  if (mode_ == Mode::Intro) {
    float t = modeTime_;
    Vector3 b = w_.bomb;
    if (t < 3.6f) {
      float k = t / 3.6f;
      s = {{b.x + 2.6f - 1.6f * k, 1.1f + 0.5f * k, b.z + 3.4f - 0.5f * k}, {b.x, 0.9f, b.z}, 46};
    } else if (t < 7.2f) {
      float k = (t - 3.6f) / 3.6f;
      s = {{40 - 7 * k, 5.2f, 40.2f}, {30 - 6 * k, 1.0f, 30}, 52};
    } else {
      float k = smooth(7.2f, 10.5f, t);
      s = {{p.pos.x + 2.4f - 1.5f * k, 0.5f + 1.6f * k, p.pos.z + 1.2f + 1.5f * k}, {p.pos.x, 1.15f, p.pos.z}, 46};
    }
    AnimInput in;
    in.anim = t < 9.4f ? Anim::Crouch : Anim::Idle;
    p.anim.update(in, std::min(dt, 0.02f));
    p.anim.solve(p.pos, p.yaw);
    for (Guard& g : guards_) {
      AnimInput gi;
      gi.hold = Hold::Rifle;
      g.anim.update(gi, std::min(dt, 0.02f));
      g.anim.solve(g.pos, g.yaw);
    }
    rig_.snap(s);
    cutSouth_ = 1e6f;
    return;
  }

  if (mode_ == Mode::Dying) {
    float k = modeTime_ * 0.12f;
    s = {{p.pos.x + 3.0f * std::sin(k), p.pos.y + 5.2f - modeTime_ * 0.3f, p.pos.z + 3.2f * std::cos(k)}, p.pos + Vector3{0, 0.4f, 0}, 42};
    rate = 2.5f;
  } else if (vent) {
    Vector3 eye = p.pos + Vector3{0, 0.40f, 0} + yawDir(p.yaw) * 0.05f;
    s = firstPersonShot(eye, p.yaw, -0.05f, 74);
    rate = 16;
  } else if (p.firstPerson) {
    s = firstPersonShot(playerEye(), p.fpYaw, p.fpPitch, 60);
    rate = 22;
  } else if (p.wall) {
    s = wallShot(w_.col, p.pos, p.wallNormal, p.wallSide, p.corner);
    rate = 7;
  } else {
    int room = w_.roomAt(p.pos);
    const RoomStyle& st = w_.style(std::max(room, 0));
    camDist_ = mixf(camDist_, st.dist * 0.87f, damp(2.5f, dt));
    camPitch_ = mixf(camPitch_, st.pitch, damp(2.5f, dt));
    Vector3 ahead = yawDir(p.yaw) * (0.35f * std::min(p.speed, 5.0f) / 5.0f * 3.0f);
    Vector3 aim = p.pos + ahead + Vector3{0, 0, -0.4f};
    if (room >= 0 && room < (int)w_.file.rooms.size()) {
      // Keep the frame inside the room: less void behind the walls.
      const auto& q = w_.file.rooms[room];
      const float mx = 3.2f, mz = 2.4f;
      if (q.w > mx * 2 && p.pos.x > q.x && p.pos.x < q.x + q.w) aim.x = clampf(aim.x, q.x + mx, q.x + q.w - mx);
      if (q.d > mz * 2 && p.pos.z > q.z && p.pos.z < q.z + q.d) aim.z = std::min(aim.z, q.z + q.d - mz);
    }
    camAim_ = Vector3Distance(camAim_, aim) > 6 ? aim : camAim_ + (aim - camAim_) * damp(7, dt);
    s = overheadShot(camAim_, camPitch_, camDist_, 42);
    cutLow_ = mixf(cutLow_, p.stance == Stance::Prone ? 0.10f : 0.42f, damp(8, dt));
    if (p.choke > 0 || p.disarming) s = overheadShot(p.pos, 38, 5.5f, 42);
    // Cut walls at the south edge of the room.
    float south = 1e6f;
    if (room >= 0 && room < (int)w_.file.rooms.size()) south = w_.file.rooms[room].z + w_.file.rooms[room].d;
    south = std::max(south, p.pos.z + 0.35f);
    cutSouth_ = cutSouth_ > 1e5f || std::fabs(cutSouth_ - south) > 20 ? south : mixf(cutSouth_, south, damp(9, dt));
  }
  rig_.follow(s, dt, rate);
}
