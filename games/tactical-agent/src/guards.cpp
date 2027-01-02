// Guard behaviour: patrols, senses, suspicion, global alert phases and combat.
#include <algorithm>

#include "game.hpp"

using namespace eng;

namespace {
constexpr float kAlertSeconds = 11, kEvasionSeconds = 15, kCautionSeconds = 22;
constexpr float kGuardWalk = 1.45f, kGuardHurry = 2.5f, kGuardRun = 4.1f;
}  // namespace

float Game::visionRange() const { return phase_ == Phase::Alert ? 17.0f : phase_ == Phase::Infiltration ? 9.5f : 11.5f; }
float Game::visionHalf() const { return phase_ == Phase::Alert ? 1.0f : phase_ == Phase::Infiltration ? 0.56f : 0.68f; }

void Game::setState(Guard& g, GuardState s) {
  if (g.state == s) return;
  g.state = s;
  g.stateTime = 0;
  g.path.clear();
  g.repath = 0;
  g.burst = 0;
  g.look = 0;
  g.running = false;
}

void Game::setMark(Guard& g, char m) {
  if (g.mark == m && g.markTime > 0.3f) return;
  g.mark = m;
  g.markTime = m == '!' ? 1.3f : 1.7f;
}

// Visibility of the player for an eye at a given position and heading.
bool Game::canSee(Vector3 eye, float yaw, float range, float half, float* dist) const {
  const Player& p = p_;
  float dy = std::fabs(p.pos.y + 1.0f - eye.y);
  if (dy > 1.9f) range *= 0.62f;  // people rarely look up or down
  float d = distXZ(eye, p.pos);
  *dist = d;
  if (d > range) return false;
  if (d > 2.5f && w_.inVent(p.pos)) return false;  // too dark in the ducts
  if (d > 0.9f && std::fabs(wrapAngle(yawTo(eye, p.pos) - yaw)) > half) return false;
  if (p.boxOn && p.speed < 0.1f && phase_ != Phase::Alert && d > 1.3f) return false;  // just a box...
  const float top = p.stance == Stance::Stand ? (p.boxOn ? 0.95f : 1.55f) : p.stance == Stance::Crouch ? 0.95f : 0.32f;
  for (float h : {top, top * 0.55f})
    if (w_.col.clear(eye, p.pos + Vector3{0, h, 0}, SolidSight)) return true;
  return false;
}

void Game::raiseAlert(Vector3 at, const Guard* by) {
  lastKnown_ = at;
  bool fresh = phase_ != Phase::Alert;
  phase_ = Phase::Alert;
  counter_ = 99.99f;
  if (!fresh) return;
  stats_.alerts++;
  snd_.play(Sfx::Alert);
  reinforceTimer_ = 2.5f;
  for (Guard& g : guards_) {
    if (!g.active()) continue;
    float d = distXZ(g.pos, at);
    if (&g == by || d < 26) {
      setState(g, GuardState::Attack);
      g.delay = &g == by ? 0.45f : 0.6f + d * 0.05f;
      g.interest = at;
      g.suspicion = 1;
      setMark(g, '!');
    }
  }
  radioTime_ = 0;
  radioQueue_.clear();
  updateMusic();
}

void Game::startEvasion(Vector3 at) {
  lastKnown_ = at;
  if (phase_ == Phase::Alert) return;
  phase_ = Phase::Evasion;
  counter_ = 99.99f;
  updateMusic();
}

void Game::noise(Vector3 pos, float radius, bool gunshot) {
  for (Guard& g : guards_) {
    if (!g.active() || g.state == GuardState::Attack || g.state == GuardState::Leave) continue;
    Vector3 ear = g.pos + Vector3{0, 1.6f, 0}, src = pos + Vector3{0, 1.0f, 0};
    float d = Vector3Distance(ear, src);
    if (!w_.col.clear(ear, src, SolidSight)) d *= 1.45f;  // muffled by walls
    if (d > radius) continue;
    g.interest = pos;
    if (gunshot) {
      setMark(g, '!');
      setState(g, GuardState::Search);
      g.delay = rng_.range(0.3f, 0.7f);
      lastKnown_ = pos;
      if (phase_ != Phase::Evasion) snd_.playAt(Sfx::Radio, g.pos, p_.pos, 0.9f, 30);
      startEvasion(pos);
      continue;
    }
    if (g.state == GuardState::Search) {
      g.path.clear();
      g.goal = pos;
      continue;
    }
    if (g.state == GuardState::Curious && g.stateTime < 0.5f) continue;
    if (g.state != GuardState::Investigate) {
      setMark(g, '?');
      snd_.playAt(Sfx::Suspicious, g.pos, p_.pos, 0.9f, 22);
      setState(g, GuardState::Curious);
      g.suspicion = std::max(g.suspicion, 0.35f);
    } else {
      g.path.clear();
      g.repath = 0;
    }
  }
}

void Game::face(Guard& g, float yaw, float rate, float dt) { g.yaw = turnTowards(g.yaw, yaw, rate * dt); }

bool Game::moveAlong(Guard& g, Vector3 goal, float speed, float dt) {
  g.repath -= dt;
  if (g.path.empty() || Vector3Distance(goal, g.goal) > 0.8f || g.stuck > 0.8f) {
    if (g.repath > 0 && g.stuck <= 0.8f && !g.path.empty()) {
      // keep following the current path for now
    } else {
      g.path = w_.nav.findPath(g.pos, goal);
      g.pathIdx = 0;
      g.goal = goal;
      g.repath = 0.4f + rng_.unit() * 0.2f;
      g.stuck = 0;
      if (g.path.empty()) {
        g.speed = 0;
        return true;  // unreachable: behave as if arrived
      }
    }
  }
  while (g.pathIdx < g.path.size() && distXZ(g.pos, g.path[g.pathIdx]) < 0.25f) g.pathIdx++;
  if (g.pathIdx >= g.path.size()) {
    g.speed = 0;
    g.path.clear();
    return true;
  }
  Vector3 to = g.path[g.pathIdx] - g.pos;
  to.y = 0;
  float want = yawOf(to.x, to.z), diff = std::fabs(wrapAngle(want - g.yaw));
  face(g, want, speed > 3 ? 11.0f : 5.5f, dt);
  float v = speed * (diff > 1.2f ? 0.0f : diff > 0.5f ? 0.5f : 1.0f);
  g.speed = approach(g.speed, v, dt * 12);
  Vector3 before = g.pos;
  g.pos = w_.col.move(g.pos, Vector3Normalize(to) * std::min(g.speed * dt, Vector3Length(to)), 0.28f, 1.7f);
  float y = w_.col.floorAt(g.pos.x, g.pos.z, g.pos.y + 0.45f).y;
  g.pos.y = y > g.pos.y ? std::min(y, g.pos.y + 6 * dt) : std::max(y, g.pos.y - 7 * dt);
  if (distXZ(before, g.pos) < g.speed * dt * 0.3f && v > 0.5f) g.stuck += dt;
  else g.stuck = 0;
  return false;
}

void Game::killGuard(Guard& g, bool fromBehind) {
  setState(g, GuardState::Dead);
  g.suspicion = 0;
  g.markTime = 0;
  g.sees = false;
  g.running = fromBehind;  // reused: falls forward
  stats_.kills++;
  snd_.playAt(Sfx::Thud, g.pos, p_.pos, 0.8f, 20, 0.9f);
  if (rng_.unit() < 0.55f) items_.push_back({rng_.unit() < 0.65f ? ItemType::Ammo : ItemType::Ration, g.pos + Vector3{0.4f, 0, 0.2f}, false, 40});
}

void Game::spawnReinforcements() {
  // Two or three men enter from the far side, out of sight.
  std::vector<Vector3> doors = w_.reinforcements;
  std::sort(doors.begin(), doors.end(), [&](Vector3 a, Vector3 b) { return distXZ(a, p_.pos) < distXZ(b, p_.pos); });
  for (Vector3 d : doors) {
    if (distXZ(d, p_.pos) < 11) continue;
    for (int i = 0; i < 2 && reinforced_ < 5; i++) {
      Guard g;
      g.name = "renfort" + std::to_string(++reinforced_);
      g.pos = w_.nav.snap(d + Vector3{i * 0.9f, 0, 0});
      g.state = GuardState::Attack;
      g.delay = i * 0.4f;
      g.interest = lastKnown_;
      guards_.push_back(g);
    }
    break;
  }
  if (radioTime_ <= 0) snd_.play(Sfx::Radio, 0.6f);
}

void Game::stepPhase(float dt) {
  if (phase_ == Phase::Infiltration) return;
  bool seen = false;
  for (const Guard& g : guards_) seen |= g.active() && g.sees;
  for (const SecurityCam& c : cams_) seen |= c.alive && c.sees;
  if (phase_ == Phase::Alert) {
    if (reinforceTimer_ > 0 && (reinforceTimer_ -= dt) <= 0) spawnReinforcements();
    if (seen) {
      counter_ = 99.99f;
      lastKnown_ = p_.pos;
    } else counter_ -= 99.99f * dt / kAlertSeconds;
    if (counter_ <= 0) {
      phase_ = Phase::Evasion;
      counter_ = 99.99f;
      for (Guard& g : guards_)
        if (g.state == GuardState::Attack) {
          setState(g, GuardState::Search);
          g.delay = rng_.range(0.1f, 0.8f);
        }
      updateMusic();
    }
  } else if (phase_ == Phase::Evasion) {
    counter_ -= 99.99f * dt / kEvasionSeconds;
    if (counter_ <= 0) {
      phase_ = Phase::Caution;
      counter_ = 99.99f;
      for (Guard& g : guards_)
        if (g.state == GuardState::Search || g.state == GuardState::Investigate)
          setState(g, g.spawn >= 0 ? GuardState::Return : GuardState::Leave);
      snd_.play(Sfx::Radio, 0.5f);
      updateMusic();
    }
  } else {
    counter_ -= 99.99f * dt / kCautionSeconds;
    if (counter_ <= 0) {
      phase_ = Phase::Infiltration;
      counter_ = 0;
      reinforced_ = 0;
      updateMusic();
    }
  }
}

void Game::stepGuards(float dt) {
  for (Guard& g : guards_) stepGuard(g, dt);
  // Keep bodies apart.
  for (size_t i = 0; i < guards_.size(); i++)
    for (size_t j = i + 1; j < guards_.size(); j++) {
      Guard &a = guards_[i], &b = guards_[j];
      if (!a.active() || !b.active() || std::fabs(a.pos.y - b.pos.y) > 1) continue;
      float d = distXZ(a.pos, b.pos);
      if (d > 0.7f || d < 0.001f) continue;
      Vector3 n{(a.pos.x - b.pos.x) / d, 0, (a.pos.z - b.pos.z) / d};
      // A bit of sideways motion lets two men pass each other in a corridor.
      Vector3 push = (n + Vector3{n.z, 0, -n.x} * 0.6f) * ((0.7f - d) * 0.5f);
      a.pos = w_.col.move(a.pos, push, 0.28f, 1.7f);
      b.pos = w_.col.move(b.pos, push * -1.0f, 0.28f, 1.7f);
    }
  guards_.erase(std::remove_if(guards_.begin(), guards_.end(),
                               [&](const Guard& g) { return (g.spawn < 0 && g.state == GuardState::Leave && g.stateTime > 1e5f); }),
                guards_.end());
}

void Game::stepGuard(Guard& g, float dt) {
  g.stateTime += dt;
  g.markTime -= dt;
  g.fireTimer -= dt;
  AnimInput in;
  in.hold = Hold::Rifle;

  if (g.state == GuardState::Dead) {
    in.anim = g.running ? Anim::DeathFront : Anim::Death;
    in.hold = Hold::None;
    g.anim.update(in, dt);
    g.anim.solve(g.pos, g.yaw);
    return;
  }
  if (g.state == GuardState::Choked) {
    in.anim = Anim::Choked;
    in.hold = Hold::None;
    g.sees = false;
    g.anim.update(in, dt);
    g.anim.solve(g.pos, g.yaw);
    return;
  }

  // ------------------------------------------------------------- senses
  const Vector3 eye = g.pos + Vector3{0, 1.62f, 0};
  float dist = 0;
  g.sees = mode_ == Mode::Play && canSee(eye, g.yaw + g.look, visionRange(), visionHalf(), &dist);
  if (g.state == GuardState::Attack) {
    if (g.sees) {
      g.interest = p_.pos;
      lastKnown_ = p_.pos;
    }
  } else if (g.sees) {
    float k = 1 - dist / visionRange();
    float rate = 0.9f + 4.2f * k * k + (dist < 3.2f ? 4.0f : 0.0f);
    if (p_.stance == Stance::Prone) rate *= 0.45f;
    else if (p_.stance == Stance::Crouch) rate *= 0.7f;
    if (p_.boxOn) rate *= 0.5f;
    if (phase_ != Phase::Infiltration) rate *= 2.0f;
    float before = g.suspicion;
    g.suspicion = std::min(1.0f, g.suspicion + rate * dt);
    g.interest = p_.pos;
    if (g.suspicion >= 1) {
      raiseAlert(p_.pos, &g);
      if (g.state != GuardState::Attack) {
        setState(g, GuardState::Attack);
        setMark(g, '!');
        g.delay = 0.35f;
      }
    } else if (before < 0.3f && g.suspicion >= 0.3f && (g.state == GuardState::Patrol || g.state == GuardState::Return)) {
      setState(g, GuardState::Curious);
      setMark(g, '?');
      snd_.playAt(Sfx::Suspicious, g.pos, p_.pos, 0.9f, 22);
    }
  } else g.suspicion = std::max(0.0f, g.suspicion - dt * 0.28f);

  // Finding a fallen comrade.
  for (Guard& o : guards_) {
    if (o.state != GuardState::Dead || o.found || o.stateTime > 9 || g.state == GuardState::Attack) continue;
    if (std::fabs(o.pos.y - g.pos.y) > 1 || !inCone(eye, g.yaw, o.pos, 8, 0.6f)) continue;
    if (!w_.col.clear(eye, o.pos + Vector3{0, 0.3f, 0}, SolidSight)) continue;
    o.found = true;
    setMark(g, '!');
    snd_.playAt(Sfx::Radio, g.pos, p_.pos, 1, 30);
    setState(g, GuardState::Search);
    g.interest = o.pos;
    startEvasion(o.pos);
  }

  // ---------------------------------------------------------- behaviour
  bool aiming = false;
  if (g.delay > 0 && (g.state == GuardState::Attack || g.state == GuardState::Search)) {
    g.delay -= dt;
    g.speed = 0;
    face(g, yawTo(g.pos, g.interest), 9, dt);
    in.anim = Anim::Surprised;
  } else {
    switch (g.state) {
      case GuardState::Patrol: {
        const std::vector<Waypoint>& route = w_.guards[g.spawn].route;
        if (g.wait > 0) {
          g.wait -= dt;
          g.speed = 0;
          const Waypoint& at = route[(g.wp + route.size() - 1) % route.size()];
          if (at.hasYaw && g.started && g.wait < 1e5f) face(g, at.yaw, 3.5f, dt);
          g.look = g.wait < 1e5f ? 0.55f * std::sin(time_ * 1.9f + g.spawn) * smooth(0.1f, 0.5f, g.wait) : 0;
        } else {
          g.look = 0;
          g.started = true;
          const Waypoint& to = route[g.wp];
          if (moveAlong(g, to.pos, phase_ == Phase::Caution ? kGuardWalk * 1.35f : kGuardWalk, dt)) {
            g.wait = to.wait;
            g.wp = (g.wp + 1) % route.size();
          }
        }
        break;
      }
      case GuardState::Curious:
        g.speed = 0;
        face(g, yawTo(g.pos, g.interest), 4.5f, dt);
        if (g.stateTime > 1.1f) {
          setState(g, GuardState::Investigate);
        }
        break;
      case GuardState::Investigate: {
        bool there = moveAlong(g, g.interest, kGuardWalk * 1.25f, dt) || distXZ(g.pos, g.interest) < 1.0f;
        if (!there) g.wait = 2.6f;
        else {
          g.wait -= dt;
          g.speed = 0;
          g.look = 0.9f * std::sin(time_ * 2.2f);
          if (g.wait <= 0) setState(g, GuardState::Return);
        }
        if (g.stateTime > 22) setState(g, GuardState::Return);
        break;
      }
      case GuardState::Attack: {
        if (g.sees && dist < 15) {
          float want = dist > 7.5f ? kGuardHurry : 0;
          face(g, yawTo(g.pos, p_.pos), 9, dt);
          if (want > 0 && g.burst == 0 && g.fireTimer > 0.35f) moveAlong(g, p_.pos, want, dt);
          else g.speed = 0;
          aiming = true;
          if (g.fireTimer <= 0 && std::fabs(wrapAngle(yawTo(g.pos, p_.pos) - g.yaw)) < 0.25f) {
            if (g.burst <= 0) {
              g.burst = 3;
              g.fireTimer = 0.28f;  // shouldering the rifle
              break;
            }
            g.burst--;
            g.fireTimer = g.burst > 0 ? 0.10f : rng_.range(0.9f, 1.6f);
            g.anim.recoil();
            g.anim.solve(g.pos, g.yaw);
            Vector3 muzzle = g.anim.muzzle(Hold::Rifle);
            float chance = clampf(0.66f - dist * 0.035f, 0.10f, 0.6f);
            if (p_.speed > 3) chance *= 0.55f;
            if (p_.stance == Stance::Prone) chance *= 0.6f;
            bool hit = rng_.unit() < chance;
            Vector3 aim = p_.pos + Vector3{0, p_.stance == Stance::Prone ? 0.3f : 1.1f, 0};
            if (!hit) aim = aim + Vector3{rng_.range(-0.7f, 0.7f), rng_.range(-0.3f, 0.7f), rng_.range(-0.7f, 0.7f)};
            Vector3 dir = Vector3Normalize(aim - eye);
            RayHit wall = w_.col.raycast(eye, eye + dir * 30, SolidShot);
            Vector3 end = wall.point;
            if (hit && Vector3Distance(eye, end) > dist - 0.3f) {
              end = aim;
              hurtPlayer(7, g.pos);
            } else if (wall.hit) spawnImpact(wall.point, wall.normal, false);
            tracers_.push_back({muzzle, end, 0.06f});
            parts_.push_back({muzzle, {}, 0.05f, 0.05f, 0.65f, 0, 0, {255, 226, 160, 255}, a_.flash, Blend::Additive});
            r_.addFlash({muzzle, {1.9f, 1.5f, 0.9f}, 5});
            snd_.playAt(Sfx::Rifle, g.pos, p_.pos, 0.9f, 34);
          }
        } else {
          g.burst = 0;
          g.running = true;
          Vector3 goal = lastKnown_;
          if (distXZ(g.pos, lastKnown_) < 2.2f || g.wait > 0) {  // lost him: check around
            g.wait -= dt;
            if (g.wait <= 0) {
              g.interest = w_.nav.randomNear(lastKnown_, 2.5f, 8, rng_);
              g.wait = 3.0f;
            }
            goal = g.interest;
          }
          if (moveAlong(g, goal, kGuardRun, dt)) g.look = 1.0f * std::sin(time_ * 3.3f + g.pos.x);
        }
        break;
      }
      case GuardState::Search:
        if (g.wait > 0 && g.path.empty()) {
          g.wait -= dt;
          g.speed = 0;
          g.look = 0.95f * std::sin(time_ * 2.4f + g.pos.z);
          if (g.wait <= 0) g.interest = w_.nav.randomNear(lastKnown_, 3, 13, rng_);
        } else {
          g.look = 0.35f * std::sin(time_ * 2.0f);
          if (moveAlong(g, g.interest, kGuardHurry, dt)) g.wait = rng_.range(0.8f, 1.8f);
        }
        if (phase_ != Phase::Evasion && phase_ != Phase::Alert) setState(g, g.spawn >= 0 ? GuardState::Return : GuardState::Leave);
        break;
      case GuardState::Return: {
        if (g.spawn < 0) {
          setState(g, GuardState::Leave);
          break;
        }
        const std::vector<Waypoint>& route = w_.guards[g.spawn].route;
        if (moveAlong(g, route[g.wp].pos, kGuardWalk, dt)) setState(g, GuardState::Patrol);
        break;
      }
      case GuardState::Leave: {
        Vector3 exit = w_.reinforcements.front();
        for (Vector3 d : w_.reinforcements)
          if (distXZ(d, g.pos) < distXZ(exit, g.pos)) exit = d;
        if (moveAlong(g, exit, kGuardWalk * 1.2f, dt) && distXZ(g.pos, p_.pos) > 9) g.stateTime = 1e6f;  // despawn
        break;
      }
      default: break;
    }
    in.anim = g.speed > 3.2f ? Anim::Run : g.speed > 0.15f ? Anim::Walk : Anim::Idle;
  }

  // Bumping into somebody is never discreet.
  if (g.state != GuardState::Attack && g.state != GuardState::Curious && !p_.boxOn && std::fabs(p_.pos.y - g.pos.y) < 1 &&
      distXZ(g.pos, p_.pos) < 0.62f && p_.speed > 1.5f && p_.choke <= 0) {
    g.interest = p_.pos;
    setMark(g, '?');
    setState(g, GuardState::Curious);
    g.suspicion = std::max(g.suspicion, 0.5f);
  }

  in.aiming = aiming;
  in.speed = g.speed;
  in.headYaw = g.look;
  if (aiming) in.aimPitch = std::atan2(p_.pos.y + 1.1f - eye.y, std::max(dist, 0.5f));
  g.anim.update(in, dt);
  g.anim.solve(g.pos, g.yaw);
  if (g.anim.stepped() && g.speed > 0.3f) {
    bool metal = w_.col.floorAt(g.pos.x, g.pos.z, g.pos.y + 0.3f).material == SurfMetal;
    snd_.playAt(metal ? Sfx::StepMetal : Sfx::StepSoft, g.pos, p_.pos, g.speed > 3 ? 0.9f : 0.6f, 13, 0.82f);
  }
}

void Game::stepCameras(float dt) {
  for (SecurityCam& c : cams_) {
    if (!c.alive) {
      c.sees = false;
      continue;
    }
    c.t += dt;
    // Pause at both ends of the sweep.
    float s = clampf(std::sin(c.t * 0.75f) * 1.45f, -1, 1);
    if (!c.sees) c.yaw = mixf(c.yaw, c.spawn.yaw + s * c.spawn.sweep, damp(6, dt));
    float d = 0;
    c.sees = canSee(c.spawn.pos + Vector3{0, -0.1f, 0}, c.yaw, 8.5f, 0.38f, &d);
    c.suspicion = clampf(c.suspicion + (c.sees ? dt * (phase_ == Phase::Infiltration ? 0.9f : 2.5f) : -dt), 0, 1);
    if (c.sees && std::fmod(c.suspicion, 0.2f) < dt * 1.5f) snd_.play(Sfx::Tick, 0.8f);
    if (c.suspicion >= 1) raiseAlert(p_.pos, nullptr);
  }
}
