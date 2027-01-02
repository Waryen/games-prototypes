#include "game.hpp"
#include "portraits.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

using namespace eng;

static const BriefPage BRIEFING[] = {
    {"CONTROL",
     "Agent, this is Control. You are inside a shuttered munitions plant on the river. A timed charge is armed in the "
     "south assembly bay."},
    {"CONTROL",
     "Two routes reach the bay: the east catwalk over the factory floor, or the west service hall and crawl vents. Stay "
     "out of vision cones. Walls and crates break sight."},
    {"AGENT", "If they see me?"},
    {"CONTROL",
     "Suspicion first, then alert. Radar jams while the floor is hot. Break contact, hide, and wait through evasion. "
     "Knock on walls with F to lure a patrol. SHIFT walks. C crouches or crawls."},
    {"CONTROL",
     "WASD move. SPACE fires the sidearm. Hold E to disarm. V first-person. TAB or ESC pauses. F11 fullscreen. Reach "
     "the charge when you are ready."},
};
static const int BRIEFING_N = 5;
static const float DISARM_TIME = 2.8f;
static const float PLAYER_STAND_H = 1.70f;
static const float PLAYER_CROUCH_H = 1.10f;
static const float PLAYER_CRAWL_H = 0.52f;

void Game::init(bool testMode) {
  testMode_ = testMode;
  RenderSettings rs;
  rs.internalW = 320;
  rs.internalH = 240;
  rs.psx = true;
  rs.fogNear = 8.0f;
  rs.fogFar = 24.0f;
  rs.clear = Color{10, 14, 16, 255};
  rs.fogColor = {0.07f, 0.10f, 0.11f};
  rs.ambient = {0.22f, 0.26f, 0.28f};
  rs.lightDir = {0.25f, 0.82f, 0.35f};
  renderer_.init(rs);
  hudInit();
  audio_.init();
  portraitControl_ = makePortrait(false);
  portraitAgent_ = makePortrait(true);
  buildWorld();
  resetActors();
  camera_.snapHigh(player_.pos);
  if (testMode_) skipBriefing();
}

void Game::shutdown() {
  playerRig_.unload();
  for (auto& g : guards_) g.rig.unload();
  UnloadMesh(floorMesh_);
  UnloadMesh(wallMesh_);
  for (Mesh& m : wallMeshes_) UnloadMesh(m);
  wallMeshes_.clear();
  UnloadMesh(crateMesh_);
  UnloadMesh(machineMesh_);
  UnloadMesh(tankMesh_);
  UnloadMesh(catwalkMesh_);
  UnloadMesh(stairMesh_);
  UnloadMesh(ventMesh_);
  UnloadMesh(conveyorMesh_);
  UnloadMesh(grateMesh_);
  UnloadMesh(bombMesh_);
  UnloadMesh(lampMesh_);
  UnloadMesh(railMesh_);
  UnloadMesh(markerQ_);
  UnloadMesh(markerE_);
  UnloadMesh(shadowMesh_);
  UnloadMesh(pickupAmmo_);
  UnloadMesh(pickupRation_);
  UnloadMesh(pickupSupp_);
  UnloadMesh(ceilLampMesh_);
  UnloadMesh(pipeMesh_);
  UnloadMesh(lightPool_);
  UnloadTexture(floorTex_);
  UnloadTexture(wallTex_);
  UnloadTexture(crateTex_);
  UnloadTexture(metalTex_);
  UnloadTexture(hazardTex_);
  UnloadTexture(grateTex_);
  UnloadTexture(whiteTex_);
  UnloadTexture(portraitControl_);
  UnloadTexture(portraitAgent_);
  renderer_.shutdown();
  hudShutdown();
  audio_.shutdown();
}

void Game::buildWorld() {
  level_ = buildFactory();
  floorTex_ = makeFloorTex(64, 5);
  wallTex_ = makeConcreteTex(64, 11);
  crateTex_ = makeCrateTex(64, 19);
  metalTex_ = makeRustMetalTex(64, 27);
  hazardTex_ = makeHazardTex(64);
  grateTex_ = makeGrateTex(64);
  whiteTex_ = makeWhiteTex();

  floorMesh_ = makePlane(4.0f, 4.0f, WHITE, 2.0f);
  wallMesh_ = makeBox(1, 1, 1, WHITE, 1.0f);
  wallMeshes_.clear();
  for (const AABB& w : level_.walls) {
    float ww = w.max.x - w.min.x;
    float hh = w.max.y - w.min.y;
    float dd = w.max.z - w.min.z;
    float uv = std::max(ww, dd) / 2.0f;
    wallMeshes_.push_back(makeBox(ww, hh, dd, WHITE, std::max(1.0f, uv)));
  }
  crateMesh_ = makeBox(1.25f, 1.16f, 1.25f, WHITE, 1.0f);
  machineMesh_ = makeBox(1.55f, 1.9f, 1.55f, Color{180, 186, 190, 255}, 1.0f);
  tankMesh_ = makeCylinder(0.7f, 2.3f, 8, Color{150, 158, 150, 255});
  catwalkMesh_ = makeBox(FactoryLevel::CELL, 0.18f, FactoryLevel::CELL, Color{160, 150, 130, 255}, 1.0f);
  stairMesh_ = makeBox(1.5f, 0.16f, 0.42f, Color{140, 132, 118, 255}, 1.0f);
  ventMesh_ = makeBox(FactoryLevel::CELL, 0.28f, FactoryLevel::CELL, Color{90, 96, 92, 255}, 1.0f);
  conveyorMesh_ = makeBox(FactoryLevel::CELL * 0.95f, 0.12f, FactoryLevel::CELL * 0.7f, Color{70, 72, 68, 255}, 1.0f);
  grateMesh_ = makePlane(FactoryLevel::CELL * 0.98f, FactoryLevel::CELL * 0.98f, WHITE, 2.0f);
  bombMesh_ = makeBox(1.15f, 0.7f, 0.9f, Color{70, 60, 46, 255}, 1.0f);
  lampMesh_ = makeBox(0.28f, 0.18f, 0.28f, Color{255, 40, 24, 255}, 1.0f);
  railMesh_ = makeBox(FactoryLevel::CELL, 0.08f, 0.08f, Color{120, 110, 90, 255}, 1.0f);
  markerE_ = makeMarker();
  {
    eng::MeshBuilder qb;
    eng::mbBox(qb, {0, 0.34f, 0}, {0.22f, 0.08f, 0.08f}, Color{255, 220, 80, 255});
    eng::mbBox(qb, {0.08f, 0.22f, 0}, {0.08f, 0.16f, 0.08f}, Color{255, 220, 80, 255});
    eng::mbBox(qb, {0, 0.12f, 0}, {0.16f, 0.08f, 0.08f}, Color{255, 220, 80, 255});
    eng::mbBox(qb, {0, 0.02f, 0}, {0.08f, 0.08f, 0.08f}, Color{255, 220, 80, 255});
    markerQ_ = eng::mbUpload(qb);
  }
  shadowMesh_ = makePlane(0.85f, 0.85f, Color{12, 12, 12, 255}, 1.0f);
  pickupAmmo_ = makeBox(0.35f, 0.22f, 0.28f, Color{180, 160, 60, 255}, 1.0f);
  pickupRation_ = makeBox(0.32f, 0.18f, 0.32f, Color{70, 140, 80, 255}, 1.0f);
  pickupSupp_ = makeBox(0.18f, 0.18f, 0.55f, Color{40, 40, 44, 255}, 1.0f);

  ceilLampMesh_ = makeBox(0.16f, 0.08f, 0.16f, Color{210, 150, 80, 255});
  pipeMesh_ = makeCylinder(0.12f, 3.2f, 8, Color{70, 86, 90, 255});
  lightPool_ = makePlane(1.5f, 1.5f, Color{120, 90, 50, 255});

  CharacterPalette spy;
  spy.suit = Color{62, 86, 112, 255};
  spy.skin = Color{198, 156, 122, 255};
  spy.accent = Color{58, 78, 62, 255};
  spy.boot = Color{22, 24, 28, 255};
  spy.vest = Color{32, 42, 54, 255};
  playerRig_.build(spy, CharacterRole::Operative);
}

void Game::resetActors() {
  player_ = Player{};
  player_.pos = level_.spawn;
  player_.yaw = 0;
  guards_.clear();
  CharacterPalette gp;
  gp.suit = Color{196, 198, 188, 255};
  gp.skin = Color{176, 160, 140, 255};
  gp.accent = Color{120, 124, 118, 255};
  gp.boot = Color{48, 50, 48, 255};
  gp.vest = Color{92, 98, 90, 255};
  for (size_t i = 0; i < level_.guards.size(); i++) {
    Guard g;
    g.id = level_.guards[i].id;
    g.pos = level_.guards[i].pos;
    g.yaw = level_.guards[i].yaw;
    g.waypoints = level_.guards[i].waypoints;
    g.wait = 0.3f + i * 0.08f;
    g.rig.build(gp, CharacterRole::Guard);
    guards_.push_back(std::move(g));
  }
  for (auto& p : level_.pickups) p.taken = false;
  timeLeft_ = 8 * 60;
  missionTime_ = 0;
  phase_ = Phase::Infiltrate;
  phaseTimer_ = 0;
  alertCount_ = 0;
  kills_ = 0;
  tracers_.clear();
  noises_.clear();
  message_.clear();
  loseReason_.clear();
  mode_ = testMode_ ? GameMode::Play : GameMode::Title;
  quit_ = false;
}

void Game::restart(bool keepBriefingSkip) {
  for (auto& g : guards_) g.rig.unload();
  resetActors();
  camera_.snapHigh(player_.pos);
  if (keepBriefingSkip || testMode_) skipBriefing();
  else {
    mode_ = GameMode::Title;
    briefingIndex_ = 0;
    briefingChars_ = 0;
    audio_.setMusic(MusicTrack::None);
  }
}

void Game::skipBriefing() {
  mode_ = GameMode::Play;
  briefingIndex_ = BRIEFING_N;
  audio_.setMusic(MusicTrack::Infiltration);
}

void Game::setPlayer(float x, float z, float yaw) {
  player_.pos.x = x;
  player_.pos.z = z;
  player_.yaw = yaw;
  player_.pos.y = groundHeight(x, z, player_.pos.y + 1.0f, level_.platforms, 3.0f);
  if (level_.inCrawl(x, z)) player_.stance = Stance::Crawl;
  else if (player_.stance == Stance::Crawl) player_.stance = Stance::Stand;
  camera_.snapHigh(player_.pos);
}

void Game::setGuard(const std::string& id, float x, float z, float yaw) {
  for (auto& g : guards_) {
    if (g.id != id) continue;
    g.pos.x = x;
    g.pos.z = z;
    g.yaw = yaw;
    g.state = GuardState::Patrol;
    g.wait = 999;
    g.suspicion = 0;
  }
}

void Game::freezeGuard(const std::string& id) {
  for (auto& g : guards_)
    if (g.id == id) g.wait = 9999;
}

void Game::teleportToBomb() {
  setPlayer(level_.bomb.x, level_.bomb.z + 1.1f, 3.14159f);
}

void Game::neutralizeGuards() {
  for (auto& g : guards_) {
    g.alive = false;
    g.state = GuardState::Down;
  }
  phase_ = Phase::Infiltrate;
}

void Game::damage(float n) {
  player_.health -= n;
  if (player_.health <= 0) {
    player_.health = 0;
    player_.alive = false;
    lose("You were killed in action.");
  }
}

std::string Game::dumpState() const {
  std::ostringstream o;
  const char* mode = "briefing";
  if (mode_ == GameMode::Play) mode = "play";
  else if (mode_ == GameMode::Pause) mode = "pause";
  else if (mode_ == GameMode::Won) mode = "won";
  else if (mode_ == GameMode::Lost) mode = "lost";
  else if (mode_ == GameMode::Continue) mode = "continue";
  else if (mode_ == GameMode::Title) mode = "title";
  const char* phase = "infiltrate";
  if (phase_ == Phase::Caution) phase = "caution";
  else if (phase_ == Phase::Alert) phase = "alert";
  else if (phase_ == Phase::Evasion) phase = "evasion";
  o << "mode " << mode << "\n";
  o << "phase " << phase << "\n";
  o << "ammo " << player_.ammo << "\n";
  o << "health " << player_.health << "\n";
  o << "alerts " << alertCount_ << "\n";
  o << "kills " << kills_ << "\n";
  o << "player " << player_.pos.x << " " << player_.pos.y << " " << player_.pos.z << " " << player_.yaw << "\n";
  o << "stance " << (int)player_.stance << "\n";
  o << "time " << missionTime_ << "\n";
  for (const auto& g : guards_) {
    const char* st = "patrol";
    if (g.state == GuardState::Suspicious) st = "suspicious";
    else if (g.state == GuardState::Alert) st = "alert";
    else if (g.state == GuardState::Search) st = "search";
    else if (g.state == GuardState::Down) st = "down";
    o << "guard " << g.id << " " << g.pos.x << " " << g.pos.z << " " << g.yaw << " " << st << " "
      << (g.alive ? 1 : 0) << " " << g.suspicion << "\n";
  }
  return o.str();
}

float Game::stanceHeight() const {
  if (player_.stance == Stance::Crawl) return PLAYER_CRAWL_H;
  if (player_.stance == Stance::Crouch) return PLAYER_CROUCH_H;
  return PLAYER_STAND_H;
}

float Game::eyeHeight() const { return player_.pos.y + stanceHeight() * 0.88f; }

AnimState Game::playerAnim() const {
  if (!player_.alive) return AnimState::Death;
  if (player_.fireCd > 0.18f) return AnimState::Shoot;
  if (player_.aiming) return AnimState::Aim;
  if (player_.stance == Stance::Crawl) return AnimState::Crawl;
  if (player_.stance == Stance::Crouch) return AnimState::Crouch;
  return AnimState::Idle;
}

void Game::flash(const char* text) {
  message_ = text;
  messageTimer_ = 1.8f;
}

void Game::emitNoise(Vector3 p, float radius) { noises_.push_back(Noise{p, radius}); }

void Game::win() {
  mode_ = GameMode::Won;
  audio_.play(Sfx::Confirm);
  audio_.setMusic(MusicTrack::None);
}

void Game::lose(const char* reason) {
  mode_ = GameMode::Continue;
  loseReason_ = reason;
  audio_.play(Sfx::Explosion);
  audio_.setMusic(MusicTrack::None);
}

void Game::updateBriefing(float dt) {
  if (input_.pressed(KEY_ENTER) || input_.pressed(KEY_SPACE) || input_.pressed(KEY_E)) {
    const BriefPage& page = BRIEFING[briefingIndex_];
    if (briefingChars_ < (float)std::strlen(page.text)) {
      briefingChars_ = (float)std::strlen(page.text);
    } else if (briefingIndex_ < BRIEFING_N - 1) {
      briefingIndex_++;
      briefingChars_ = 0;
      audio_.play(Sfx::Codec);
    } else {
      skipBriefing();
      audio_.play(Sfx::Confirm);
    }
  } else {
    const BriefPage& page = BRIEFING[briefingIndex_];
    if (briefingChars_ < (float)std::strlen(page.text)) briefingChars_ += dt * 52.0f;
  }
}

bool Game::guardSees(const Guard& g) const {
  if (!player_.alive || !g.alive) return false;
  float range = 9.4f;
  float half = 0.62f;
  if (player_.stance == Stance::Crouch) {
    range = 6.4f;
    half = 0.52f;
  }
  if (player_.stance == Stance::Crawl) {
    range = 4.4f;
    half = 0.42f;
  }
  if (player_.hugging) range *= 0.82f;
  Vector3 eye{g.pos.x, g.pos.y + 1.55f, g.pos.z};
  Vector3 tgt{player_.pos.x, player_.pos.y + stanceHeight() * 0.7f, player_.pos.z};
  if (!inVisionCone(eye, g.yaw, tgt, range, half)) return false;
  return lineOfSight(eye, tgt, level_.losBlockers);
}

void Game::beginAlert(Guard& g) {
  if (g.state != GuardState::Alert) audio_.play(Sfx::Alert);
  g.state = GuardState::Alert;
  g.suspicion = 1;
  g.hasLast = true;
  if (phase_ != Phase::Alert) alertCount_++;
  phase_ = Phase::Alert;
  phaseTimer_ = 18.0f;
  flash("ALERT");
  audio_.setMusic(MusicTrack::Alert);
  for (auto& other : guards_) {
    if (!other.alive || &other == &g) continue;
    if (distxz(other.pos.x, other.pos.z, g.pos.x, g.pos.z) < 18.0f) {
      other.state = GuardState::Alert;
      other.lastKnown = g.hasLast ? g.lastKnown : player_.pos;
      other.hasLast = true;
      other.suspicion = 1;
      other.path.clear();
    }
  }
}

void Game::hear(Guard& g) {
  for (const auto& n : noises_) {
    if (distxz(g.pos.x, g.pos.z, n.pos.x, n.pos.z) <= n.radius) {
      g.lastKnown = n.pos;
      g.hasLast = true;
      if (n.radius >= 16.0f) beginAlert(g);
      else if (g.state == GuardState::Patrol) {
        g.state = GuardState::Suspicious;
        g.suspicion = std::max(g.suspicion, 0.45f);
        audio_.play(Sfx::Suspicious);
      }
    }
  }
}

void Game::followPath(Guard& g, float dt, float speed) {
  if (g.path.empty() || g.pathI >= (int)g.path.size()) return;
  Vector3 t = g.path[g.pathI];
  float dx = t.x - g.pos.x, dz = t.z - g.pos.z;
  float dist = std::sqrt(dx * dx + dz * dz);
  if (dist < 0.22f) {
    g.pathI++;
    return;
  }
  g.yaw = angleLerp(g.yaw, yawFromDir(dx, dz), 1.0f - std::exp(-8.0f * dt));
  g.pos.x += (dx / dist) * speed * dt;
  g.pos.z += (dz / dist) * speed * dt;
}

void Game::patrol(Guard& g, float dt) {
  if (g.wait > 0) {
    g.wait -= dt;
    return;
  }
  Vector3 wp = g.waypoints[g.wp];
  if (g.path.empty() || g.pathI >= (int)g.path.size()) {
    g.path = level_.nav.findPath(g.pos, wp);
    g.pathI = 0;
  }
  followPath(g, dt, 1.55f);
  if (distxz(g.pos.x, g.pos.z, wp.x, wp.z) < 0.35f) {
    g.wp = (g.wp + 1) % (int)g.waypoints.size();
    g.wait = 0.55f;
    g.path.clear();
  }
}

void Game::search(Guard& g, float dt, bool sees) {
  if (sees) {
    g.state = GuardState::Alert;
    return;
  }
  g.searchTimer -= dt;
  Vector3 target = g.hasLast ? g.lastKnown : g.pos;
  g.repath -= dt;
  if (g.path.empty() || g.repath <= 0) {
    g.path = level_.nav.findPath(g.pos, target);
    g.pathI = 0;
    g.repath = 0.8f;
  }
  if (distxz(g.pos.x, g.pos.z, target.x, target.z) > 0.45f) followPath(g, dt, 2.05f);
  else g.yaw += dt * 1.8f;
  if (g.searchTimer <= 0) {
    g.state = GuardState::Patrol;
    g.suspicion = 0;
    g.hasLast = false;
    g.path.clear();
  }
}

void Game::guardShoot(Guard& g) {
  g.fireCd = 0.85f;
  audio_.play(Sfx::Gunshot, 0.7f);
  Vector3 muzzle{g.pos.x + std::sin(g.yaw) * 0.5f, g.pos.y + 1.2f, g.pos.z + std::cos(g.yaw) * 0.5f};
  Vector3 end{player_.pos.x, player_.pos.y + 1.0f, player_.pos.z};
  tracers_.push_back(Tracer{muzzle, end, 0.08f});
  if (guardSees(g) && GetRandomValue(0, 100) < 70) {
    player_.health -= 12;
    audio_.play(Sfx::Hit);
    flash("Hit!");
    if (player_.health <= 0) {
      player_.health = 0;
      player_.alive = false;
      lose("You were killed in action.");
    }
  }
}

void Game::playerShoot() {
  Player& p = player_;
  if (p.ammo <= 0) {
    flash("No ammunition");
    audio_.play(Sfx::Empty);
    return;
  }
  p.ammo -= 1;
  p.fireCd = 0.28f;
  audio_.play(p.suppressor ? Sfx::GunshotSuppressed : Sfx::Gunshot);
  emitNoise(p.pos, p.suppressor ? 7.0f : 20.0f);
  Vector3 origin{p.pos.x, eyeHeight() - 0.15f, p.pos.z};
  Vector3 dir{std::sin(p.yaw), p.firstPerson ? std::sin(p.pitch) : 0.0f, std::cos(p.yaw)};
  dir = vnorm(dir);
  RayHit wall = raycastAABBs(origin, dir, 16.0f, level_.losBlockers);
  float hitDist = wall.hit ? wall.dist : 16.0f;
  Guard* hit = nullptr;
  for (auto& g : guards_) {
    if (!g.alive) continue;
    Vector3 to = vsub(Vector3{g.pos.x, g.pos.y + 1.1f, g.pos.z}, origin);
    float proj = vdot(to, dir);
    if (proj < 0.2f || proj > hitDist) continue;
    Vector3 closest = vadd(origin, vscale(dir, proj));
    if (distxz(closest.x, closest.z, g.pos.x, g.pos.z) < 0.55f && std::fabs(closest.y - (g.pos.y + 1.1f)) < 0.9f) {
      hit = &g;
      hitDist = proj;
    }
  }
  Vector3 end = vadd(origin, vscale(dir, hitDist));
  tracers_.push_back(Tracer{origin, end, 0.08f});
  if (hit) {
    hit->alive = false;
    hit->state = GuardState::Down;
    kills_++;
    audio_.play(Sfx::Hit);
    flash("Guard down");
  }
  if (!p.suppressor) {
    for (auto& g : guards_) {
      if (!g.alive) continue;
      if (distxz(g.pos.x, g.pos.z, p.pos.x, p.pos.z) < 18.0f) {
        g.lastKnown = p.pos;
        g.hasLast = true;
        beginAlert(g);
      }
    }
  }
}

void Game::updatePickups() {
  for (auto& pk : level_.pickups) {
    if (pk.taken) continue;
    if (distxz(player_.pos.x, player_.pos.z, pk.pos.x, pk.pos.z) < 0.85f &&
        std::fabs(player_.pos.y - pk.pos.y) < 1.2f) {
      pk.taken = true;
      audio_.play(Sfx::Pickup);
      if (pk.kind == 0) {
        player_.ammo += 8;
        flash("Ammunition");
      } else if (pk.kind == 1) {
        player_.rations += 1;
        flash("Ration");
      } else {
        player_.suppressor = true;
        flash("Suppressor attached");
      }
    }
  }
}

void Game::updatePlayer(float dt) {
  Player& p = player_;
  if (input_.pressed(KEY_V)) p.firstPerson = !p.firstPerson;
  if (input_.pressed(KEY_C)) {
    if (p.stance == Stance::Stand) p.stance = Stance::Crouch;
    else if (p.stance == Stance::Crouch) p.stance = Stance::Crawl;
    else p.stance = Stance::Stand;
  }
  if (level_.inCrawl(p.pos.x, p.pos.z)) p.stance = Stance::Crawl;
  else if (p.stance == Stance::Crawl && !level_.inCrawl(p.pos.x, p.pos.z) &&
           ceilingBlocks(p.pos, p.radius, PLAYER_CROUCH_H, level_.ceilings))
    p.stance = Stance::Crawl;

  Vector2 axis = input_.moveAxis();
  // Screen-relative: W is -Z (north), matching the high camera looking toward -Z? 
  // Camera sits at +Z looking at player, so W should decrease Z to walk "into" the screen.
  float mx = axis.x;
  float mz = axis.y;  // axis.y is -1 for W
  bool sneak = input_.down(KEY_LEFT_SHIFT) || input_.down(KEY_RIGHT_SHIFT);
  float speed = 3.6f;
  if (p.stance == Stance::Crouch) speed = 1.9f;
  if (p.stance == Stance::Crawl) speed = 1.15f;
  if (sneak) speed *= 0.55f;

  WallNear wall = nearestWall(p.pos, level_.walls);
  p.hugging = false;
  if (wall.dist < 0.62f && (mx != 0 || mz != 0) && p.stance != Stance::Crawl) {
    float into = mx * -wall.normal.x + mz * -wall.normal.z;
    if (into > 0.35f) {
      p.hugging = true;
      p.hugNormal = wall.normal;
      float tx = -wall.normal.z;
      float tz = wall.normal.x;
      float along = mx * tx + mz * tz;
      p.peek = lerpf(p.peek, clampf(along, -1.0f, 1.0f) * 0.9f, 1.0f - std::exp(-10.0f * dt));
      mx *= 0.42f;
      mz *= 0.42f;
    }
  }
  if (!p.hugging) p.peek = lerpf(p.peek, 0.0f, 1.0f - std::exp(-8.0f * dt));

  if (p.firstPerson) {
    Vector2 look = input_.lookAxis();
    p.yaw += look.x * dt * 2.2f;
    p.pitch = clampf(p.pitch - look.y * dt * 1.8f, -1.1f, 1.1f);
    float fx = std::sin(p.yaw), fz = std::cos(p.yaw);
    float rx = std::cos(p.yaw), rz = -std::sin(p.yaw);
    float fwd = -axis.y;
    mx = rx * axis.x + fx * fwd;
    mz = rz * axis.x + fz * fwd;
  }

  float moving = std::sqrt(mx * mx + mz * mz);
  if (moving > 0.05f) {
    if (!p.firstPerson) p.yaw = yawFromDir(mx, mz);
    p.pos.x += mx * speed * dt;
    p.pos.z += mz * speed * dt;
    p.stepTimer -= dt;
    if (p.stepTimer <= 0) {
      bool metal = level_.isMetal(p.pos.x, p.pos.z);
      if (p.stance != Stance::Stand || sneak) audio_.play(Sfx::FootstepCrouch);
      else audio_.play(metal ? Sfx::FootstepMetal : Sfx::Footstep);
      float noise = 6.4f;
      if (sneak || p.stance == Stance::Crouch) noise = 2.4f;
      if (p.stance == Stance::Crawl) noise = 1.4f;
      if (metal && p.stance == Stance::Stand && !sneak) noise = 9.5f;
      if (!sneak && p.stance == Stance::Stand) noise = std::max(noise, 7.2f);
      emitNoise(p.pos, noise);
      p.stepTimer = (p.stance == Stance::Stand && !sneak) ? 0.28f : 0.42f;
    }
  }

  p.pos = resolveCapsuleAABBs(p.pos, p.radius, stanceHeight(), level_.solids);
  p.pos.x = clampf(p.pos.x, p.radius, level_.width - p.radius);
  p.pos.z = clampf(p.pos.z, p.radius, level_.depth - p.radius);
  float gy = groundHeight(p.pos.x, p.pos.z, p.pos.y, level_.platforms, 0.62f);
  p.pos.y = lerpf(p.pos.y, gy, 1.0f - std::exp(-14.0f * dt));

  p.fireCd = std::max(0.0f, p.fireCd - dt);
  p.knockCd = std::max(0.0f, p.knockCd - dt);
  p.aiming = input_.down(KEY_SPACE);
  if (input_.pressed(KEY_SPACE) && p.fireCd <= 0) playerShoot();

  if (input_.pressed(KEY_F) && p.knockCd <= 0 && wall.dist < 0.85f) {
    p.knockCd = 0.7f;
    audio_.play(Sfx::Knock);
    emitNoise(p.pos, 11.0f);
    flash("Knock");
  }

  if (input_.pressed(KEY_Q) && p.rations > 0 && p.health < 100) {
    p.rations--;
    p.health = std::min(100.0f, p.health + 40.0f);
    audio_.play(Sfx::Pickup);
    flash("Ration used");
  }

  bool nearBomb = distxz(p.pos.x, p.pos.z, level_.bomb.x, level_.bomb.z) < 1.6f && p.pos.y < 1.0f;
  if (nearBomb && input_.down(KEY_E)) {
    p.disarm += dt;
    if ((int)(p.disarm * 6) != (int)((p.disarm - dt) * 6)) audio_.play(Sfx::Disarm);
    if (p.disarm >= DISARM_TIME) win();
  } else {
    p.disarm = std::max(0.0f, p.disarm - dt * 1.6f);
  }
  if (nearBomb && p.disarm <= 0) flash("Hold E to disarm the charge");

  updatePickups();

  AnimState st = playerAnim();
  if (p.hugging) st = AnimState::WallHug;
  else if (moving > 0.05f && p.stance == Stance::Stand) st = sneak ? AnimState::Walk : AnimState::Run;
  else if (moving > 0.05f && p.stance == Stance::Crouch) st = AnimState::Crouch;
  else if (moving > 0.05f && p.stance == Stance::Crawl) st = AnimState::Crawl;
  else if (p.aiming) st = AnimState::Aim;
  playerRig_.update(dt, st, moving * speed);
}

void Game::updateGuards(float dt) {
  for (auto& g : guards_) {
    g.markerBob += dt;
    if (!g.alive) {
      g.rig.update(dt, AnimState::Death, 0);
      continue;
    }
    bool sees = guardSees(g);
    if (sees) {
      float dist = distxz(g.pos.x, g.pos.z, player_.pos.x, player_.pos.z);
      float rate = (player_.stance == Stance::Stand ? 1.0f : 0.55f) * (1.15f - dist / 14.0f);
      g.suspicion = clampf(g.suspicion + dt * std::max(0.25f, rate), 0, 1);
      g.lastKnown = player_.pos;
      g.hasLast = true;
      if (g.suspicion >= 0.38f && g.state == GuardState::Patrol) {
        g.state = GuardState::Suspicious;
        audio_.play(Sfx::Suspicious);
      }
      if (g.suspicion >= 1.0f) beginAlert(g);
    } else if (g.state == GuardState::Patrol || g.state == GuardState::Suspicious) {
      g.suspicion = std::max(0.0f, g.suspicion - dt * 0.35f);
      if (g.suspicion <= 0.05f && g.state == GuardState::Suspicious) g.state = GuardState::Patrol;
    }
    hear(g);

    if (g.state == GuardState::Patrol) patrol(g, dt);
    else if (g.state == GuardState::Suspicious) {
      if (g.hasLast) g.yaw = angleLerp(g.yaw, yawFromDir(g.lastKnown.x - g.pos.x, g.lastKnown.z - g.pos.z),
                                       1.0f - std::exp(-6.0f * dt));
      else g.yaw += dt * 1.4f;
    } else if (g.state == GuardState::Alert) {
      Vector3 target = sees ? player_.pos : (g.hasLast ? g.lastKnown : g.pos);
      g.repath -= dt;
      if (g.path.empty() || g.repath <= 0) {
        g.path = level_.nav.findPath(g.pos, target);
        g.pathI = 0;
        g.repath = 0.45f;
      }
      followPath(g, dt, 2.7f);
      g.yaw = angleLerp(g.yaw, yawFromDir(target.x - g.pos.x, target.z - g.pos.z), 1.0f - std::exp(-10.0f * dt));
      if (!sees) {
        g.state = GuardState::Search;
        g.searchTimer = 7.0f;
      }
    } else if (g.state == GuardState::Search) {
      search(g, dt, sees);
    }

    g.pos = resolveCapsuleAABBs(g.pos, 0.38f, 1.7f, level_.solids);
    float gy = groundHeight(g.pos.x, g.pos.z, g.pos.y, level_.platforms, 0.7f);
    g.pos.y = gy;

    if ((g.state == GuardState::Alert || g.state == GuardState::Search) && sees) {
      g.fireCd -= dt;
      if (g.fireCd <= 0 && distxz(g.pos.x, g.pos.z, player_.pos.x, player_.pos.z) < 11.0f) guardShoot(g);
    } else {
      g.fireCd = std::max(0.2f, g.fireCd - dt);
    }

    AnimState st = AnimState::Walk;
    if (g.state == GuardState::Alert) st = AnimState::Aim;
    else if (g.state == GuardState::Suspicious) st = AnimState::Look;
    else if (g.state == GuardState::Search) st = AnimState::Walk;
    else if (g.wait > 0.2f) st = (!closeup_ && (int)(g.markerBob * 0.35f) % 7 == 0) ? AnimState::Yawn : AnimState::Look;
    g.rig.update(dt, st, 1.5f);
  }
}

void Game::updatePhase(float dt) {
  bool anyAlert = false, anySearch = false, anySus = false;
  for (const auto& g : guards_) {
    if (!g.alive) continue;
    if (g.state == GuardState::Alert) anyAlert = true;
    if (g.state == GuardState::Search) anySearch = true;
    if (g.state == GuardState::Suspicious) anySus = true;
  }
  if (anyAlert) {
    phase_ = Phase::Alert;
    phaseTimer_ = std::max(phaseTimer_, 8.0f);
    audio_.setMusic(MusicTrack::Alert);
  } else if (phase_ == Phase::Alert && !anyAlert) {
    phase_ = Phase::Evasion;
    phaseTimer_ = 12.0f;
    audio_.setMusic(MusicTrack::Evasion);
    flash("EVASION");
  } else if (phase_ == Phase::Evasion) {
    phaseTimer_ -= dt;
    if (anySearch) phaseTimer_ = std::max(phaseTimer_, 4.0f);
    if (phaseTimer_ <= 0 && !anySearch) {
      phase_ = Phase::Caution;
      phaseTimer_ = 8.0f;
      audio_.setMusic(MusicTrack::Caution);
      flash("CAUTION");
    }
  } else if (phase_ == Phase::Caution) {
    phaseTimer_ -= dt;
    if (anySus) phaseTimer_ = std::max(phaseTimer_, 3.0f);
    if (phaseTimer_ <= 0 && !anySus) {
      phase_ = Phase::Infiltrate;
      audio_.setMusic(MusicTrack::Infiltration);
      flash("Radar restored");
    }
  } else if (anySus) {
    phase_ = Phase::Caution;
    phaseTimer_ = 6.0f;
    audio_.setMusic(MusicTrack::Caution);
  }
}

void Game::update(float dt) {
  if (input_.pressed(KEY_M)) {
    muted_ = !muted_;
    audio_.setMuted(muted_);
  }
  if (input_.pressed(KEY_F11) || (input_.down(KEY_LEFT_ALT) && input_.pressed(KEY_ENTER))) ToggleFullscreen();
  if (input_.pressed(KEY_F2)) renderer_.setCrt(!renderer_.crt());

  if (mode_ == GameMode::Title) {
    if (input_.pressed(KEY_ENTER) || input_.pressed(KEY_SPACE)) {
      mode_ = GameMode::Briefing;
      briefingIndex_ = 0;
      briefingChars_ = 0;
      audio_.play(Sfx::CodecRing);
    }
    camera_.followHigh(player_.pos, dt, 3.0f);
    return;
  }
  if (mode_ == GameMode::Briefing) {
    updateBriefing(dt);
    camera_.followHigh(player_.pos, dt, 3.0f);
    return;
  }
  if (mode_ == GameMode::Won) {
    if (input_.pressed(KEY_R) || input_.pressed(KEY_ENTER) || input_.pressed(KEY_SPACE)) restart(false);
    return;
  }
  if (mode_ == GameMode::Continue) {
    if (input_.pressed(KEY_UP) || input_.pressed(KEY_W) || input_.pressed(KEY_DOWN) || input_.pressed(KEY_S))
      overSel_ = 1 - overSel_;
    if (input_.pressed(KEY_ENTER) || input_.pressed(KEY_SPACE)) {
      if (overSel_ == 1) {
        quit_ = true;
        return;
      }
      continues_++;
      player_.alive = true;
      player_.health = 100;
      player_.pos = level_.spawn;
      player_.stance = Stance::Stand;
      mode_ = GameMode::Play;
      phase_ = Phase::Infiltrate;
      audio_.setMusic(MusicTrack::Infiltration);
    }
    if (input_.pressed(KEY_R)) restart(false);
    return;
  }
  if (mode_ == GameMode::Lost) {
    if (input_.pressed(KEY_R) || input_.pressed(KEY_ENTER)) restart(false);
    return;
  }

  if (input_.pressed(KEY_TAB) || input_.pressed(KEY_ESCAPE)) {
    mode_ = (mode_ == GameMode::Pause) ? GameMode::Play : GameMode::Pause;
  }
  if (mode_ == GameMode::Pause) {
    if (input_.pressed(KEY_R)) restart(false);
    return;
  }

  timeLeft_ -= dt;
  missionTime_ += dt;
  if (timeLeft_ <= 0) {
    timeLeft_ = 0;
    mode_ = GameMode::Lost;
    loseReason_ = "The charge detonated.";
    audio_.play(Sfx::Explosion);
    audio_.setMusic(MusicTrack::None);
    return;
  }

  updatePlayer(dt);
  updateGuards(dt);
  updatePhase(dt);
  for (auto& t : tracers_) t.life -= dt;
  tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.life <= 0; }),
                 tracers_.end());
  noises_.clear();
  if (messageTimer_ > 0) messageTimer_ -= dt;
  bombBlink_ += dt;
  radarSweep_ += dt * 2.4f;

  if (closeup_) {
    Vector3 focus = player_.pos;
    float yaw = player_.yaw;
    if (closeupGuard_) {
      for (const auto& g : guards_) {
        if (g.id == "warehouse") {
          focus = g.pos;
          yaw = g.yaw;
        }
      }
    }
    float fx = std::sin(yaw), fz = std::cos(yaw);
    auto blocked = [&](Vector3 p) {
      for (const auto& box : level_.walls) {
        if (p.x > box.min.x - 0.2f && p.x < box.max.x + 0.2f && p.z > box.min.z - 0.2f && p.z < box.max.z + 0.2f &&
            p.y > box.min.y && p.y < box.max.y)
          return true;
      }
      return false;
    };
    Vector3 candidates[4] = {
        {focus.x + fx * 3.3f + fz * 1.0f, focus.y + 1.48f, focus.z + fz * 3.3f - fx * 1.0f},
        {focus.x + fx * 3.3f - fz * 1.0f, focus.y + 1.48f, focus.z + fz * 3.3f + fx * 1.0f},
        {focus.x + fx * 3.6f, focus.y + 1.42f, focus.z + fz * 3.6f},
        {focus.x - fx * 3.2f, focus.y + 1.50f, focus.z - fz * 3.2f},
    };
    camera_.cam.position = candidates[2];
    for (const Vector3& c : candidates) {
      if (!blocked(c)) {
        camera_.cam.position = c;
        break;
      }
    }
    camera_.cam.target = {focus.x, focus.y + 1.08f, focus.z};
    camera_.cam.fovy = 36.0f;
  } else if (player_.firstPerson) {
    camera_.firstPerson({player_.pos.x, eyeHeight(), player_.pos.z}, player_.yaw, player_.pitch);
  } else if (player_.hugging) {
    camera_.wallHugView(player_.pos, player_.hugNormal, player_.peek, dt);
  } else if (inCorridor()) {
    camera_.corridorView(player_.pos, player_.yaw, dt);
  } else {
    camera_.followClose(player_.pos, dt);
  }
}

bool Game::inCorridor() const {
  int walls = 0;
  const float dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (auto& d : dirs) {
    for (float t = 0.6f; t < 2.4f; t += 0.4f) {
      Vector3 p{player_.pos.x + d[0] * t, player_.pos.y + 0.8f, player_.pos.z + d[1] * t};
      bool hit = false;
      for (const auto& box : level_.walls) {
        if (pointInAABB(p, box)) {
          hit = true;
          break;
        }
      }
      if (hit) {
        walls++;
        break;
      }
    }
  }
  return walls >= 2;
}

void Game::drawWorld() {
  renderer_.beginScene(camera_.cam);

  for (float z = 2.0f; z < level_.depth; z += 4.0f) {
    for (float x = 2.0f; x < level_.width; x += 4.0f) {
      Entity floor;
      floor.mesh = floorMesh_;
      floor.texture = floorTex_;
      floor.hasMesh = true;
      floor.position = {x, 0, z};
      renderer_.drawEntity(floor);
    }
  }

  for (const auto& g : level_.grates) {
    Entity e;
    e.mesh = grateMesh_;
    e.texture = grateTex_;
    e.hasMesh = true;
    e.position = {g.x, 0.02f, g.z};
    renderer_.drawEntity(e);
  }
  for (const auto& c : level_.conveyors) {
    Entity e;
    e.mesh = conveyorMesh_;
    e.texture = metalTex_;
    e.hasMesh = true;
    e.position = {c.x, 0.08f, c.z};
    renderer_.drawEntity(e);
  }

  // Ceiling lamps and warm floor pools.
  for (int r = 2; r < level_.rows - 1; r += 4) {
    for (int c = 2; c < level_.cols - 1; c += 5) {
      if (level_.at(c, r) == '#') continue;
      Vector3 p = cellCenter(c, r);
      Entity lamp;
      lamp.mesh = ceilLampMesh_;
      lamp.texture = whiteTex_;
      lamp.hasMesh = true;
      lamp.unlit = true;
      lamp.position = {p.x, 2.55f, p.z};
      lamp.tint = Color{170, 120, 64, 255};
      renderer_.drawEntity(lamp);
      Entity pool;
      pool.mesh = lightPool_;
      pool.texture = whiteTex_;
      pool.hasMesh = true;
      pool.unlit = true;
      pool.position = {p.x, 0.03f, p.z};
      pool.tint = Color{90, 70, 40, 255};
      renderer_.drawEntity(pool);
    }
  }
  for (int i = 0; i < 6; i++) {
    Entity pipe;
    pipe.mesh = pipeMesh_;
    pipe.texture = metalTex_;
    pipe.hasMesh = true;
    pipe.position = {4.2f, 2.45f, 3.2f + i * 0.35f};
    pipe.roll = 1.57f;
    renderer_.drawEntity(pipe);
  }

  for (size_t i = 0; i < level_.walls.size(); i++) {
    const AABB& w = level_.walls[i];
    Entity e;
    e.mesh = wallMeshes_[i];
    e.texture = wallTex_;
    e.hasMesh = true;
    e.position = {(w.min.x + w.max.x) * 0.5f, (w.min.y + w.max.y) * 0.5f, (w.min.z + w.max.z) * 0.5f};
    renderer_.drawEntity(e);
  }
  for (const auto& c : level_.crates) {
    Entity e;
    e.mesh = crateMesh_;
    e.texture = crateTex_;
    e.hasMesh = true;
    e.position = {c.x, 0.58f, c.z};
    renderer_.drawEntity(e);
  }
  for (const auto& m : level_.machines) {
    Entity e;
    e.mesh = machineMesh_;
    e.texture = metalTex_;
    e.hasMesh = true;
    e.position = {m.x, 0.95f, m.z};
    renderer_.drawEntity(e);
    Entity stripe;
    stripe.mesh = wallMesh_;
    stripe.texture = hazardTex_;
    stripe.hasMesh = true;
    stripe.position = {m.x, 0.18f, m.z};
    stripe.scale = {1.6f, 0.12f, 1.6f};
    renderer_.drawEntity(stripe);
  }
  for (const auto& t : level_.tanks) {
    Entity e;
    e.mesh = tankMesh_;
    e.texture = metalTex_;
    e.hasMesh = true;
    e.position = {t.x, 1.15f, t.z};
    renderer_.drawEntity(e);
  }
  // Hangar truck silhouette beside the tanks.
  {
    Entity cab;
    cab.mesh = machineMesh_;
    cab.texture = metalTex_;
    cab.hasMesh = true;
    cab.position = {49.2f, 0.85f, 19.4f};
    cab.scale = {0.7f, 0.55f, 0.85f};
    cab.tint = Color{120, 128, 124, 255};
    renderer_.drawEntity(cab);
    Entity bed = cab;
    bed.position = {51.1f, 0.72f, 19.4f};
    bed.scale = {1.15f, 0.42f, 0.9f};
    renderer_.drawEntity(bed);
    Entity wheel;
    wheel.mesh = tankMesh_;
    wheel.texture = metalTex_;
    wheel.hasMesh = true;
    wheel.tint = Color{28, 30, 30, 255};
    wheel.scale = {0.38f, 0.16f, 0.38f};
    wheel.position = {49.4f, 0.28f, 18.7f};
    renderer_.drawEntity(wheel);
    wheel.position.z = 20.1f;
    renderer_.drawEntity(wheel);
    wheel.position = {51.6f, 0.28f, 18.7f};
    renderer_.drawEntity(wheel);
    wheel.position.z = 20.1f;
    renderer_.drawEntity(wheel);
  }
  for (const auto& c : level_.catwalks) {
    Entity e;
    e.mesh = catwalkMesh_;
    e.texture = metalTex_;
    e.hasMesh = true;
    e.position = {c.x, 2.35f, c.z};
    renderer_.drawEntity(e);
    Entity rail;
    rail.mesh = railMesh_;
    rail.texture = metalTex_;
    rail.hasMesh = true;
    rail.position = {c.x, 2.7f, c.z - FactoryLevel::CELL * 0.48f};
    renderer_.drawEntity(rail);
  }
  for (const auto& s : level_.stairs) {
    for (int i = 0; i < 5; i++) {
      Entity e;
      e.mesh = stairMesh_;
      e.texture = metalTex_;
      e.hasMesh = true;
      e.position = {s.x, 0.28f + i * 0.42f, s.z - 0.8f + i * 0.38f};
      renderer_.drawEntity(e);
    }
  }
  for (const auto& v : level_.vents) {
    // Open-top duct so the high camera can still see a crawling player.
    Entity left;
    left.mesh = wallMesh_;
    left.texture = metalTex_;
    left.hasMesh = true;
    left.position = {v.x - 0.92f, 0.7f, v.z};
    left.scale = {0.12f, 1.15f, FactoryLevel::CELL};
    renderer_.drawEntity(left);
    Entity right = left;
    right.position.x = v.x + 0.92f;
    renderer_.drawEntity(right);
    Entity lip;
    lip.mesh = ventMesh_;
    lip.texture = metalTex_;
    lip.hasMesh = true;
    lip.position = {v.x, 1.22f, v.z - 0.85f};
    lip.scale = {1.0f, 0.35f, 0.18f};
    renderer_.drawEntity(lip);
  }

  for (const auto& pk : level_.pickups) {
    if (pk.taken) continue;
    Entity e;
    e.hasMesh = true;
    e.unlit = true;
    e.position = {pk.pos.x, 0.2f + std::sin((float)GetTime() * 3.0f) * 0.05f, pk.pos.z};
    e.mesh = pk.kind == 0 ? pickupAmmo_ : (pk.kind == 1 ? pickupRation_ : pickupSupp_);
    e.texture = whiteTex_;
    renderer_.drawEntity(e);
  }

  Entity bomb;
  bomb.mesh = bombMesh_;
  bomb.texture = crateTex_;
  bomb.hasMesh = true;
  bomb.position = {level_.bomb.x, 0.35f, level_.bomb.z};
  renderer_.drawEntity(bomb);
  Entity lamp;
  lamp.mesh = lampMesh_;
  lamp.texture = whiteTex_;
  lamp.hasMesh = true;
  lamp.unlit = true;
  lamp.position = {level_.bomb.x, 0.78f, level_.bomb.z};
  float blink = (std::sin(bombBlink_ * 8.0f) + 1.0f) * 0.5f;
  lamp.tint = Color{255, (unsigned char)(40 + blink * 50), 20, 255};
  renderer_.drawEntity(lamp);

  if (!player_.firstPerson) {
    Entity sh;
    sh.mesh = shadowMesh_;
    sh.texture = whiteTex_;
    sh.hasMesh = true;
    sh.unlit = true;
    sh.position = {player_.pos.x, player_.pos.y + 0.03f, player_.pos.z};
    renderer_.drawEntity(sh);
    playerRig_.draw(renderer_, player_.pos, player_.yaw, player_.alive || mode_ != GameMode::Lost);
  }

  for (auto& g : guards_) {
    if (g.alive) {
      Entity sh;
      sh.mesh = shadowMesh_;
      sh.texture = whiteTex_;
      sh.hasMesh = true;
      sh.unlit = true;
      sh.position = {g.pos.x, g.pos.y + 0.03f, g.pos.z};
      renderer_.drawEntity(sh);
    }
    g.rig.draw(renderer_, g.pos, g.yaw, true);
    if (g.alive && (g.state == GuardState::Suspicious || g.state == GuardState::Alert || g.state == GuardState::Search)) {
      Entity mk;
      mk.mesh = g.state == GuardState::Suspicious ? markerQ_ : markerE_;
      mk.texture = whiteTex_;
      mk.hasMesh = true;
      mk.unlit = true;
      float pop = g.state == GuardState::Suspicious ? 1.0f : 1.25f;
      mk.position = {g.pos.x, g.pos.y + 2.15f + std::sin(g.markerBob * 8.0f) * 0.06f, g.pos.z};
      mk.scale = {pop, pop, pop};
      mk.tint = g.state == GuardState::Suspicious ? Color{255, 220, 70, 255} : Color{255, 48, 36, 255};
      renderer_.drawEntity(mk);
    }
  }

  for (const auto& t : tracers_) {
    Vector3 mid = vscale(vadd(t.a, t.b), 0.5f);
    Vector3 d = vsub(t.b, t.a);
    float len = vlen(d);
    Entity e;
    e.mesh = wallMesh_;
    e.texture = whiteTex_;
    e.hasMesh = true;
    e.unlit = true;
    e.position = mid;
    e.yaw = yawFromDir(d.x, d.z);
    e.scale = {0.05f, 0.05f, std::max(0.2f, len)};
    e.tint = Color{255, 230, 120, 255};
    renderer_.drawEntity(e);
  }

  renderer_.endScene();
}

void Game::drawRadar(int x, int y, int size) {
  bool jam = phase_ == Phase::Alert || phase_ == Phase::Evasion;
  hudRect(x, y, size, size, jam ? Color{8, 18, 16, 220} : Color{4, 18, 16, 220});
  hudRectLines(x, y, size, size, Color{60, 170, 130, 255});
  if (jam) {
    for (int i = 0; i < 90; i++) {
      int sx = x + (int)(GetRandomValue(0, size - 2));
      int sy = y + (int)(GetRandomValue(0, size - 2));
      DrawRectangle(sx, sy, 2, 2, Color{80, 200, 150, (unsigned char)GetRandomValue(40, 160)});
    }
    hudTextCenter("JAMMING", x + size / 2, y + size / 2 - 6, 8, Color{140, 230, 180, 255});
    return;
  }
  for (int gx = 0; gx <= 4; gx++) DrawLine(x + gx * size / 4, y, x + gx * size / 4, y + size, Color{30, 80, 64, 120});
  for (int gy = 0; gy <= 4; gy++) DrawLine(x, y + gy * size / 4, x + size, y + gy * size / 4, Color{30, 80, 64, 120});
  float sx = (float)size / level_.width;
  float sz = (float)size / level_.depth;
  for (const AABB& w : level_.walls) {
    DrawRectangle(x + (int)(w.min.x * sx), y + (int)(w.min.z * sz), std::max(1, (int)((w.max.x - w.min.x) * sx)),
                  std::max(1, (int)((w.max.z - w.min.z) * sz)), Color{42, 51, 40, 255});
  }
  for (const auto& c : level_.crates) {
    DrawRectangle(x + (int)((c.x - 0.6f) * sx), y + (int)((c.z - 0.6f) * sz), 3, 3, Color{106, 84, 48, 255});
  }
  DrawRectangle(x + (int)(level_.bomb.x * sx) - 2, y + (int)(level_.bomb.z * sz) - 2, 4, 4, Color{210, 58, 42, 255});
  for (const auto& g : guards_) {
    if (!g.alive) continue;
    int gx = x + (int)(g.pos.x * sx);
    int gz = y + (int)(g.pos.z * sz);
    DrawCircle(gx, gz, 2, g.state == GuardState::Suspicious ? Color{224, 192, 64, 255} : Color{208, 112, 64, 255});
    float range = 9.2f * sx;
    float a0 = g.yaw - 0.62f;
    float a1 = g.yaw + 0.62f;
    Vector2 p0{(float)gx, (float)gz};
    Vector2 p1{gx + std::sin(a0) * range, gz + std::cos(a0) * range};
    Vector2 p2{gx + std::sin(a1) * range, gz + std::cos(a1) * range};
    DrawTriangle(p0, p1, p2, Color{220, 160, 60, 70});
  }
  int px = x + (int)(player_.pos.x * sx);
  int pz = y + (int)(player_.pos.z * sz);
  DrawCircle(px, pz, 3, Color{214, 240, 168, 255});
  // Soliton sweep
  float ang = radarSweep_;
  DrawLine(x + size / 2, y + size / 2, x + size / 2 + (int)(std::cos(ang) * size * 0.48f),
           y + size / 2 + (int)(std::sin(ang) * size * 0.48f), Color{120, 200, 110, 90});
}

void Game::drawCodecPortrait(int x, int y, int who) {
  Texture2D tex = who == 0 ? portraitControl_ : portraitAgent_;
  DrawTextureEx(tex, Vector2{(float)x, (float)y}, 0, 1.7f, Color{180, 255, 190, 255});
  DrawRectangleLines(x, y, 163, 163, Color{90, 200, 120, 255});
}

void Game::drawTitle() {
  int w = GetScreenWidth();
  int h = GetScreenHeight();
  hudRect(0, 0, w, h, Color{4, 10, 8, 200});
  hudTextCenter("TACTICAL AGENT", w / 2, h / 2 - 70, 40, Color{170, 230, 180, 255});
  hudTextCenter("INFILTRATION", w / 2, h / 2 - 20, 16, Color{90, 170, 120, 255});
  hudTextCenter("PRESS ENTER", w / 2, h / 2 + 40, 16, Color{140, 210, 150, 255});
  hudTextCenter("140.85", w / 2, h / 2 + 80, 16, Color{70, 140, 100, 255});
}

void Game::drawBriefing() {
  int w = GetScreenWidth();
  int h = GetScreenHeight();
  hudRect(0, 0, w, h, Color{2, 10, 6, 230});
  for (int y = 0; y < h; y += 3) DrawRectangle(0, y, w, 1, Color{0, 0, 0, 50});
  drawCodecPortrait(36, h / 2 - 80, 0);
  drawCodecPortrait(w - 200, h / 2 - 80, 1);
  hudTextCenter("140.85", w / 2, 48, 32, Color{120, 230, 150, 255});
  hudTextCenter("PTT", w / 2, 88, 16, Color{70, 160, 100, 255});
  int boxW = std::min(520, w - 420);
  int boxH = 180;
  int x = (w - boxW) / 2;
  int y = h / 2 - 20;
  hudRect(x, y, boxW, boxH, Color{4, 18, 12, 240});
  hudRectLines(x, y, boxW, boxH, Color{80, 190, 120, 255});
  const BriefPage& page = BRIEFING[briefingIndex_];
  hudText(page.from, x + 14, y + 12, 16, Color{150, 230, 170, 255});
  std::string shown(page.text, page.text + (int)std::min(briefingChars_, (float)std::strlen(page.text)));
  hudWrap(shown.c_str(), x + 14, y + 40, boxW - 28, 16, 20, Color{170, 230, 180, 255});
  hudText("ENTER / SPACE", x + 14, y + boxH - 24, 8, Color{80, 170, 110, 255});
}

void Game::drawHud() {
  int w = GetScreenWidth();
  int h = GetScreenHeight();
  const Player& p = player_;
  char buf[128];

  if (mode_ == GameMode::Play || mode_ == GameMode::Pause) {
    hudText("AGENT", 16, 12, 16, Color{180, 230, 190, 255});
    hudText("LIFE", 16, 32, 8, Color{120, 190, 140, 255});
    hudRect(16, 46, 160, 12, Color{10, 24, 18, 220});
    int lifeW = (int)(156 * clampf(p.health / 100.0f, 0, 1));
    hudRect(18, 48, lifeW, 8, p.health > 30 ? Color{70, 200, 120, 255} : Color{210, 70, 60, 255});
    hudRectLines(16, 46, 160, 12, Color{80, 160, 110, 255});

    drawRadar(w - 164, 16, 148);

    if (phase_ == Phase::Alert || phase_ == Phase::Evasion) {
      const char* label = phase_ == Phase::Alert ? "ALERT" : "EVASION";
      std::snprintf(buf, sizeof(buf), "%s  %02d", label, (int)std::ceil(phaseTimer_));
      hudTextCenter(buf, w / 2, 18, 24, phase_ == Phase::Alert ? Color{255, 70, 60, 255} : Color{255, 170, 70, 255});
    }

    hudRect(16, h - 78, 92, 62, Color{6, 16, 12, 210});
    hudRectLines(16, h - 78, 92, 62, Color{70, 150, 110, 255});
    hudText("ITEM", 24, h - 72, 8, Color{120, 190, 140, 255});
    std::snprintf(buf, sizeof(buf), "RATION %d", p.rations);
    hudText(buf, 24, h - 52, 8, Color{180, 230, 190, 255});

    hudRect(w - 124, h - 78, 108, 62, Color{6, 16, 12, 210});
    hudRectLines(w - 124, h - 78, 108, 62, Color{70, 150, 110, 255});
    hudText(p.suppressor ? "SIDEARM S" : "SIDEARM", w - 116, h - 72, 8, Color{120, 190, 140, 255});
    std::snprintf(buf, sizeof(buf), "%02d/12", p.ammo);
    hudText(buf, w - 116, h - 50, 16, Color{190, 240, 200, 255});
  }

  if (p.disarm > 0 && mode_ == GameMode::Play) {
    int bw = 220;
    hudRect(w / 2 - bw / 2, h - 60, bw, 12, Color{26, 34, 24, 255});
    hudRect(w / 2 - bw / 2, h - 60, (int)(bw * (p.disarm / DISARM_TIME)), 12, Color{210, 178, 74, 255});
    hudTextCenter("DISARMING", w / 2, h - 78, 14, Color{234, 217, 138, 255});
  }
  if (messageTimer_ > 0 && mode_ == GameMode::Play) {
    hudTextCenter(message_.c_str(), w / 2, 42, 16, Color{240, 226, 160, 255});
  }
  if (mode_ == GameMode::Title) drawTitle();
  if (mode_ == GameMode::Briefing) drawBriefing();
  if (mode_ == GameMode::Pause) {
    hudRect(0, 0, w, h, Color{0, 0, 0, 140});
    hudTextCenter("PAUSED", w / 2, h / 2 - 28, 28, Color{232, 240, 200, 255});
    hudTextCenter("TAB / ESC resume    R restart    F2 CRT    M mute", w / 2, h / 2 + 12, 14, Color{197, 210, 176, 255});
  }
  if (mode_ == GameMode::Won) {
    hudRect(0, 0, w, h, Color{0, 0, 0, 160});
    hudTextCenter("MISSION COMPLETE", w / 2, h / 2 - 70, 32, Color{180, 240, 190, 255});
    const char* rank = "ROOKIE";
    if (alertCount_ == 0 && kills_ == 0) rank = "GHOST";
    else if (alertCount_ <= 1 && kills_ <= 2) rank = "WOLF";
    std::snprintf(buf, sizeof(buf), "RANK  %s", rank);
    hudTextCenter(buf, w / 2, h / 2 - 24, 24, Color{220, 210, 120, 255});
    std::snprintf(buf, sizeof(buf), "TIME %d    ALERTS %d    KILLS %d", (int)missionTime_, alertCount_, kills_);
    hudTextCenter(buf, w / 2, h / 2 + 12, 16, Color{170, 220, 180, 255});
    hudTextCenter("PRESS R", w / 2, h / 2 + 48, 16, Color{120, 180, 140, 255});
  }
  if (mode_ == GameMode::Continue) {
    hudRect(0, 0, w, h, Color{0, 0, 0, 170});
    hudTextCenter("GAME OVER", w / 2, h / 2 - 50, 32, Color{220, 80, 70, 255});
    hudTextCenter(overSel_ == 0 ? "> CONTINUE" : "  CONTINUE", w / 2, h / 2 + 4, 16,
                  overSel_ == 0 ? Color{200, 240, 200, 255} : Color{90, 130, 100, 255});
    hudTextCenter(overSel_ == 1 ? "> EXIT" : "  EXIT", w / 2, h / 2 + 32, 16,
                  overSel_ == 1 ? Color{200, 240, 200, 255} : Color{90, 130, 100, 255});
  }
  if (mode_ == GameMode::Lost) {
    hudRect(0, 0, w, h, Color{0, 0, 0, 170});
    hudTextCenter("MISSION FAILED", w / 2, h / 2 - 24, 28, Color{232, 200, 180, 255});
    hudTextCenter(loseReason_.c_str(), w / 2, h / 2 + 12, 14, Color{197, 210, 176, 255});
  }
}

void Game::closeupCamera(bool guard) {
  closeup_ = true;
  closeupGuard_ = guard;
}

void Game::render() {
  drawWorld();
  renderer_.present();
  drawHud();
}
