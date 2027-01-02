#include "game.hpp"

#include <algorithm>
#include <cstdio>

#include "level_data.hpp"
#include "script.hpp"

using namespace eng;

namespace {
constexpr float kMissionTime = 15 * 60.0f;
}

bool Game::init(const Options& opt, std::string& error) {
  r_.init();
  initText();
  // Loading screen: building the world and the sounds takes a moment.
  BeginDrawing();
  r_.beginHud();
  ClearBackground(BLACK);
  drawTextCentered("CHARGEMENT…", 160, 116, {110, 190, 150, 255});
  r_.endHud();
  r_.present();
  EndDrawing();

  a_.build();
  faces_.build();
  snd_.init(opt.audio);

  HumanoidLook agent;
  agent.suit = {58, 72, 88, 255};
  agent.suitDark = {34, 44, 56, 255};
  agent.vest = {40, 46, 52, 255};
  agent.skin = {204, 158, 124, 255};
  agent.hair = {66, 48, 34, 255};
  agent.accent = {104, 116, 118, 255};
  agent.headgear = Headgear::Bandana;
  agentModel_.build(agent);

  HumanoidLook guard;
  guard.suit = {122, 130, 126, 255};
  guard.suitDark = {74, 82, 82, 255};
  guard.camo = {158, 162, 154, 255};
  guard.vest = {78, 76, 58, 255};
  guard.accent = {62, 66, 66, 255};
  guard.headgear = Headgear::Balaclava;
  guard.goggles = true;
  guard.bulk = 1.06f;
  guardModel_.build(guard);

  HumanoidLook elite = guard;  // reinforcements and the men around the bomb
  elite.suit = {70, 60, 58, 255};
  elite.suitDark = {40, 34, 34, 255};
  elite.camo = {96, 78, 70, 255};
  elite.vest = {44, 44, 46, 255};
  elite.accent = {112, 36, 30, 255};
  elite.headgear = Headgear::Balaclava;
  eliteModel_.build(elite);

  {
    auto box = [](Vector3 s, Color c) {
      MeshBuilder m;
      m.boxFit({0, s.y / 2, 0}, s, c);
      return m;
    };
    itemMesh_[(int)ItemType::Ammo] = box({0.42f, 0.26f, 0.28f}, {92, 124, 76, 255}).upload();
    itemMesh_[(int)ItemType::Ration] = box({0.40f, 0.20f, 0.30f}, {188, 158, 84, 255}).upload();
    MeshBuilder s;
    s.tube({-0.24f, 0.15f, 0}, {0.24f, 0.15f, 0}, 0.07f, 8, {90, 96, 110, 255});
    itemMesh_[(int)ItemType::Suppressor] = s.upload();
    itemMesh_[(int)ItemType::Card] = box({0.34f, 0.22f, 0.03f}, {210, 80, 60, 255}).upload();
    itemMesh_[(int)ItemType::Box] = box({0.5f, 0.4f, 0.5f}, kNeutral).upload();
    MeshBuilder b;
    b.boxFit({0, 0.5f, 0}, {0.95f, 1.0f, 0.85f}, kNeutral, FaceAll & ~FaceBottom);
    boxMesh_ = b.upload();
    MeshBuilder c, arm;
    c.boxFit({0, 0, 0.06f}, {0.17f, 0.17f, 0.42f}, {150, 156, 160, 255});
    c.boxFit({0, 0, 0.28f}, {0.11f, 0.11f, 0.05f}, {30, 34, 40, 255});
    camMesh_ = c.upload();
    arm.boxFit({0, 0.16f, 0}, {0.06f, 0.3f, 0.06f}, {110, 114, 118, 255});
    arm.boxFit({0, 0.32f, -0.12f}, {0.12f, 0.06f, 0.4f}, {110, 114, 118, 255});
    camArm_ = arm.upload();
  }

  std::string text = kFactoryLevel;
  if (!opt.levelFile.empty()) {
    char* t = LoadFileText(opt.levelFile.c_str());
    if (!t) {
      error = "cannot read " + opt.levelFile;
      return false;
    }
    text = t;
    UnloadFileText(t);
  }
  if (!w_.load(text, a_, error)) return false;
  r_.setLights(w_.lights);

  input_.bind(ActUp, {KEY_W, KEY_UP}, GAMEPAD_BUTTON_LEFT_FACE_UP);
  input_.bind(ActDown, {KEY_S, KEY_DOWN}, GAMEPAD_BUTTON_LEFT_FACE_DOWN);
  input_.bind(ActLeft, {KEY_A, KEY_LEFT}, GAMEPAD_BUTTON_LEFT_FACE_LEFT);
  input_.bind(ActRight, {KEY_D, KEY_RIGHT}, GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
  input_.bind(ActWalk, {KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT}, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
  input_.bind(ActCrouch, {KEY_C}, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  input_.bind(ActFire, {KEY_SPACE}, GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
  input_.bind(ActUse, {KEY_E}, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
  input_.bind(ActKnock, {KEY_F}, GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
  input_.bind(ActView, {KEY_V}, GAMEPAD_BUTTON_RIGHT_FACE_UP);
  input_.bind(ActPause, {KEY_TAB, KEY_ESCAPE}, GAMEPAD_BUTTON_MIDDLE_RIGHT);
  input_.bind(ActRestart, {KEY_R});
  input_.bind(ActRation, {KEY_H}, GAMEPAD_BUTTON_LEFT_TRIGGER_2);
  input_.bind(ActBox, {KEY_B}, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
  input_.bind(ActOk, {KEY_ENTER, KEY_KP_ENTER, KEY_SPACE, KEY_E}, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  input_.bind(ActMute, {KEY_F3});
  input_.bind(ActCrt, {KEY_F2});
  input_.bind(ActFullscreen, {KEY_F11});

  touch_.setStick(ActUp, ActDown, ActLeft, ActRight, ActWalk);
  touch_.addButton(ActFire, "TIRER");
  touch_.addButton(ActUse, "AGIR");
  touch_.addButton(ActCrouch, "BAISSER");
  touch_.addButton(ActKnock, "FRAPPER");
  touch_.addButton(ActView, "VUE");
  touch_.addButton(ActRation, "RATION");
  touch_.addButton(ActBox, "CARTON");
  touch_.addButton(ActPause, "II");
  enableTouch(opt.touch);

  newMission();
  setMode(Mode::Title);
  return true;
}

void Game::shutdown() {
  snd_.shutdown();
  agentModel_.unload();
  guardModel_.unload();
  eliteModel_.unload();
  faces_.unload();
  w_.unload();
  a_.unload();
  shutdownText();
  r_.shutdown();
}

void Game::setMode(Mode m) {
  mode_ = m;
  modeTime_ = 0;
  menu_ = 0;
  if (m == Mode::Briefing || m == Mode::Win) {
    page_ = 0;
    chars_ = 0;
    snd_.play(Sfx::CodecOn);
  }
  updateMusic();
}

void Game::updateMusic() {
  Song s = Song::None;
  switch (mode_) {
    case Mode::Title: s = Song::Title; break;
    case Mode::Briefing: s = Song::Codec; break;
    case Mode::Win: s = Song::Codec; break;
    case Mode::Stats: s = Song::Victory; break;
    case Mode::Dying:
    case Mode::GameOver: s = Song::None; break;
    default:
      s = phase_ == Phase::Alert ? Song::Alert : phase_ == Phase::Evasion ? Song::Evasion
        : phase_ == Phase::Caution ? Song::Caution : Song::Infiltration;
  }
  snd_.player.musicVolume(mode_ == Mode::Pause ? 0.25f : 0.62f);
  snd_.music(s, s == Song::Alert ? 0.08f : 0.9f);
}

void Game::newMission() {
  p_ = Player{};
  p_.pos = w_.playerStart;
  p_.yaw = w_.playerYaw;
  stats_ = Stats{};
  timeLeft_ = kMissionTime;
  visited_.clear();
  items_.clear();
  for (const ItemSpawn& i : w_.items) items_.push_back({i.type, i.pos});
  w_.resetDynamic();
  rng_ = Rng(20261);
  resetActors();
  Checkpoint c;
  c.pos = w_.playerStart;
  c.yaw = w_.playerYaw;
  saveCheckpoint(c);
  room_ = -1;
  roomTime_ = 99;
  radioQueue_.clear();
  radioTime_ = 0;
  noticeTime_ = 0;
}

void Game::resetActors() {
  guards_.clear();
  for (size_t i = 0; i < w_.guards.size(); i++) {
    Guard g;
    g.spawn = (int)i;
    g.name = w_.guards[i].name;
    g.pos = w_.guards[i].pos;
    g.yaw = w_.guards[i].yaw;
    g.wait = 0.5f + 0.13f * i;
    guards_.push_back(g);
  }
  cams_.clear();
  for (const CameraSpawn& c : w_.cameras) cams_.push_back({c, c.yaw});
  parts_.clear();
  tracers_.clear();
  phase_ = Phase::Infiltration;
  counter_ = 0;
  reinforced_ = 0;
  reinforceTimer_ = 0;
  pain_ = 0;
  shownHealth_ = p_.health;
  p_.anim.reset();
  deathFade_ = 0;
}

void Game::saveCheckpoint(const Checkpoint& c) {
  save_.at = c;
  save_.p = p_;
  save_.items = items_;
  save_.timeLeft = timeLeft_;
  save_.doorLocked.clear();
  for (const Door& d : w_.doors) save_.doorLocked.push_back(d.locked);
}

void Game::continueMission() {
  int ammo = std::max(save_.p.ammo, 6);
  p_ = save_.p;
  p_.pos = save_.at.pos;
  p_.yaw = save_.at.yaw;
  p_.health = 100;
  p_.ammo = ammo;
  p_.stance = Stance::Stand;
  p_.wall = p_.firstPerson = p_.boxOn = p_.disarming = false;
  p_.aim = p_.cooldown = p_.knock = p_.hurt = p_.disarm = p_.choke = 0;
  p_.chokeTarget = -1;
  items_ = save_.items;
  timeLeft_ = std::max(save_.timeLeft, 180.0f);
  w_.resetDynamic();
  for (size_t i = 0; i < w_.doors.size(); i++) w_.doors[i].locked = save_.doorLocked[i];
  resetActors();
  stats_.continues++;
  setMode(Mode::Play);
  stepCamera(10);
}

void Game::notice(const std::string& s, float t) {
  notice_ = s;
  noticeTime_ = t;
}

void Game::radio(const std::string& who, const std::string& text) { radioQueue_.push_back({who, text}); }

void Game::die(const std::string& cause) {
  if (mode_ != Mode::Play) return;
  cause_ = cause;
  p_.disarming = false;
  p_.wall = p_.firstPerson = p_.boxOn = false;
  p_.health = 0;
  setMode(Mode::Dying);
  snd_.play(Sfx::GameOver, 0.9f);
}

void Game::win() {
  snd_.play(Sfx::Disarmed);
  phase_ = Phase::Infiltration;
  p_.disarming = false;
  setMode(Mode::Win);
}

void Game::step(float dt) {
  time_ += dt;
  modeTime_ += dt;
  blink_ = std::fmod(time_, 3.7f);
  if (input_.pressed(ActMute)) {
    snd_.player.setMuted(!snd_.player.muted());
    notice(snd_.player.muted() ? "SON COUPÉ" : "SON ACTIVÉ", 1.2f);
  }
  if (input_.pressed(ActCrt)) r_.setCrt(!r_.crt());

  stepTouch();
  if (mode_ == Mode::Play) stepPlay(dt);
  else stepMenus(dt);

  noticeTime_ -= dt;
  snd_.player.update(dt);
  input_.endStep();
}

void Game::stepMenus(float dt) {
  const bool ok = input_.pressed(ActOk);
  auto cursor = [&](int count) {
    int before = menu_;
    if (input_.pressed(ActUp) || input_.pressed(ActLeft)) menu_ = (menu_ + count - 1) % count;
    if (input_.pressed(ActDown) || input_.pressed(ActRight)) menu_ = (menu_ + 1) % count;
    if (menu_ != before) snd_.play(Sfx::MenuMove);
  };
  switch (mode_) {
    case Mode::Title:
      w_.update(dt, {});
      cursor(2);
      if (ok && modeTime_ > 0.3f) {
        snd_.play(Sfx::MenuOk);
        if (menu_ == 1 && touchOn_) r_.setCrt(!r_.crt());  // phone applications do not quit
        else if (menu_ == 1) quit_ = true;
        else {
          newMission();
          setMode(Mode::Briefing);
        }
      }
      if (input_.pressed(ActPause) && !touchOn_) quit_ = true;
      break;

    case Mode::Briefing:
    case Mode::Win: {
      const std::vector<Line>& lines = mode_ == Mode::Win ? kDebrief : kBriefing;
      const int total = utf8Length(lines[page_].text);
      int before = (int)chars_;
      if (modeTime_ > 0.5f) chars_ = std::min((float)total, chars_ + dt * 38);
      if ((int)chars_ / 2 != before / 2) snd_.play(Sfx::Blip);
      bool skip = input_.pressed(ActPause);
      if (ok || skip) {
        if (!skip && chars_ < total) chars_ = (float)total;
        else if (!skip && page_ + 1 < lines.size()) {
          page_++;
          chars_ = 0;
          snd_.play(Sfx::MenuMove);
        } else if (skip && page_ + 1 < lines.size()) {
          page_ = lines.size() - 1;  // jump to the last page (controls)
          chars_ = (float)utf8Length(lines[page_].text);
        } else {
          snd_.play(Sfx::CodecOff);
          setMode(mode_ == Mode::Win ? Mode::Stats : Mode::Intro);
        }
      }
      break;
    }
    case Mode::Intro:
      w_.update(dt, {});
      stepCamera(dt);
      if (modeTime_ > 10.5f || ok || input_.pressed(ActPause)) {
        setMode(Mode::Play);
        room_ = -1;
        stepCamera(10);
        radio("COMMANDANT", "Le garde du quai fait sa ronde. Attends qu'il te tourne le dos.");
        radio("COMMANDANT", "Trois accès mènent à la charge : la porte à carte, les conduits de la chaufferie, ou la passerelle du hall.");
      }
      break;

    case Mode::Pause:
      cursor(4);
      if (input_.pressed(ActPause)) {
        setMode(Mode::Play);
        break;
      }
      if (input_.pressed(ActRestart)) menu_ = 1;
      if (ok || input_.pressed(ActRestart)) {
        snd_.play(Sfx::MenuOk);
        if (menu_ == 0) setMode(Mode::Play);
        else if (menu_ == 1) {
          newMission();
          setMode(Mode::Play);
          stepCamera(10);
        } else if (menu_ == 2) r_.setCrt(!r_.crt());
        else setMode(Mode::Title);
      }
      break;

    case Mode::Dying:
      // The world keeps running in slow motion while the agent falls.
      stepWorldEvents();
      {
        AnimInput in;
        in.anim = Anim::Death;
        p_.anim.update(in, dt * 0.6f);
        p_.anim.solve(p_.pos, p_.yaw);
        for (Guard& g : guards_) g.anim.solve(g.pos, g.yaw);
      }
      stepFx(dt * 0.5f);
      stepCamera(dt);
      if (modeTime_ > 3.2f) setMode(Mode::GameOver);
      break;

    case Mode::GameOver:
      cursor(2);
      if (input_.pressed(ActRestart)) {
        newMission();
        setMode(Mode::Play);
        stepCamera(10);
      } else if (ok && modeTime_ > 0.5f) {
        snd_.play(Sfx::MenuOk);
        if (menu_ == 0) continueMission();
        else setMode(Mode::Title);
      }
      break;

    case Mode::Stats:
      if (input_.pressed(ActRestart)) {
        newMission();
        setMode(Mode::Play);
        stepCamera(10);
      } else if (ok && modeTime_ > 1.5f) setMode(Mode::Title);
      break;
    default: break;
  }
}

bool Game::lastPage() const { return page_ + 1 >= (mode_ == Mode::Win ? kDebrief : kBriefing).size(); }

void Game::stepWorldEvents() {
  for (const WorldEvent& e : w_.events) {
    if (e.type == WorldEvent::DoorMove) snd_.playAt(Sfx::Door, e.pos, p_.pos, 0.8f, 16);
    if (e.type == WorldEvent::PressSlam) {
      snd_.playAt(Sfx::Press, e.pos, p_.pos, 0.55f, 20);
      if (distXZ(e.pos, p_.pos) < 14)
        for (int i = 0; i < 8; i++) {
          float a = rng_.range(-kPi, kPi);
          parts_.push_back({e.pos + Vector3{std::sin(a) * 0.9f, 1.0f, std::cos(a) * 0.7f}, {std::sin(a) * 2.4f, rng_.range(0.5f, 2.4f), std::cos(a) * 2.4f},
                            0.4f, 0.4f, 0.05f, 0, 7, {255, 200, 110, 255}, a_.spark, Blend::Additive});
        }
    }
  }
  w_.events.clear();
}

void Game::stepPlay(float dt) {
  stats_.time += dt;
  timeLeft_ -= dt;
  roomTime_ += dt;

  if (input_.pressed(ActPause)) {
    setMode(Mode::Pause);
    snd_.play(Sfx::MenuMove);
    return;
  }
  if (input_.pressed(ActRestart)) {
    newMission();
    setMode(Mode::Play);
    stepCamera(10);
    notice("MISSION RECOMMENCÉE");
    return;
  }

  std::vector<World::Presence> actors{{p_.pos, p_.card}};
  for (const Guard& g : guards_)
    if (g.active()) actors.push_back({g.pos, true});
  w_.update(dt, actors);
  stepWorldEvents();

  stepPlayer(dt);
  if (mode_ != Mode::Play) return;
  stepGuards(dt);
  stepCameras(dt);
  stepPhase(dt);
  stepItems(dt);
  stepFx(dt);
  stepCamera(dt);

  // Entering a room: name on screen, checkpoint, advice.
  int room = w_.roomAt(p_.pos);
  if (room != room_ && room >= 0) {
    room_ = room;
    roomTime_ = 0;
    std::string name = room < (int)w_.file.rooms.size() ? w_.file.rooms[room].name : "vent";
    bool first = std::find(visited_.begin(), visited_.end(), name) == visited_.end();
    if (first) {
      visited_.push_back(name);
      for (const Line& l : kRoomAdvice)
        if (l.key == name) {  // stale advice makes room for the current area
          radioQueue_.clear();
          radioTime_ = std::min(radioTime_, 0.4f);
          radio("COMMANDANT", l.text);
        }
    }
    if (phase_ != Phase::Alert)
      for (const Checkpoint& c : w_.checkpoints)
        if (c.room == name && first) saveCheckpoint(c);
  }

  if (radioTime_ > 0) radioTime_ -= dt;
  else if (!radioQueue_.empty() && phase_ != Phase::Alert) {
    radioWho_ = radioQueue_.front().first;
    radioText_ = radioQueue_.front().second;
    radioQueue_.erase(radioQueue_.begin());
    radioTime_ = 2.2f + 0.055f * utf8Length(radioText_);
    snd_.play(Sfx::Radio, 0.5f);
  }

  if (timeLeft_ <= 0) {
    timeLeft_ = 0;
    snd_.play(Sfx::Explosion);
    die("LA CHARGE A EXPLOSÉ");
  }
}

// -------------------------------------------------------------- test hooks
namespace {
const char* modeName(Mode m) {
  static const char* n[] = {"title", "briefing", "intro", "play", "pause", "dying", "gameover", "win", "stats"};
  return n[(int)m];
}
const char* phaseName(Phase p) {
  static const char* n[] = {"infiltration", "alert", "evasion", "caution"};
  return n[(int)p];
}
const char* stateName(GuardState s) {
  static const char* n[] = {"patrol", "curious", "investigate", "attack", "search", "return", "leave", "choked", "dead"};
  return n[(int)s];
}
const char* stanceName(Stance s) {
  static const char* n[] = {"stand", "crouch", "prone"};
  return n[(int)s];
}
}  // namespace

std::string Game::queryText(const std::string& k) const {
  if (k == "mode") return modeName(mode_);
  if (k == "phase") return phaseName(phase_);
  if (k == "stance") return stanceName(p_.stance);
  if (k == "room") return room_ >= 0 ? w_.style(room_).label : "";
  size_t dot = k.find('.');
  if (dot != std::string::npos)
    for (const Guard& g : guards_)
      if (g.name == k.substr(0, dot) && k.substr(dot) == ".state") return stateName(g.state);
  return "";
}

double Game::query(const std::string& k) const {
  if (k == "x") return p_.pos.x;
  if (k == "y") return p_.pos.y;
  if (k == "z") return p_.pos.z;
  if (k == "yaw") return (p_.firstPerson ? p_.fpYaw : p_.yaw) * RAD2DEG;
  if (k == "health") return p_.health;
  if (k == "ammo") return p_.ammo;
  if (k == "rations") return p_.rations;
  if (k == "card") return p_.card;
  if (k == "suppressor") return p_.suppressor;
  if (k == "box") return p_.boxOn;
  if (k == "wall") return p_.wall;
  if (k == "firstperson") return p_.firstPerson;
  if (k == "disarm") return p_.disarm;
  if (k == "counter") return counter_;
  if (k == "timeleft") return timeLeft_;
  if (k == "page") return (double)page_;
  if (k == "alerts") return stats_.alerts;
  if (k == "kills") return stats_.kills;
  if (k == "shots") return stats_.shots;
  if (k == "continues") return stats_.continues;
  if (k == "buttons") return touch_.active();  // on-screen controls shown
  if (k == "crt") return r_.crt();
  if (k == "guards") return (double)std::count_if(guards_.begin(), guards_.end(), [](const Guard& g) { return g.active(); });
  size_t dot = k.find('.');
  if (dot != std::string::npos)
    for (const SecurityCam& c : cams_)
      if (c.spawn.name == k.substr(0, dot)) {
        std::string f = k.substr(dot + 1);
        if (f == "yaw") return c.yaw * RAD2DEG;
        if (f == "sees") return c.sees;
        if (f == "suspicion") return c.suspicion;
        if (f == "alive") return c.alive;
      }
  if (dot != std::string::npos)
    for (const Guard& g : guards_)
      if (g.name == k.substr(0, dot)) {
        std::string f = k.substr(dot + 1);
        if (f == "sees") return g.sees;
        if (f == "suspicion") return g.suspicion;
        if (f == "x") return g.pos.x;
        if (f == "y") return g.pos.y;
        if (f == "z") return g.pos.z;
        if (f == "dist") return distXZ(g.pos, p_.pos);
      }
  return std::nan("");
}

std::string Game::stateJson() const {
  char b[512];
  std::string s = "{\n";
  std::snprintf(b, sizeof b, "  \"mode\": \"%s\",\n  \"phase\": \"%s\",\n  \"counter\": %.2f,\n  \"timeLeft\": %.1f,\n  \"room\": \"%s\",\n",
                modeName(mode_), phaseName(phase_), counter_, timeLeft_, queryText("room").c_str());
  s += b;
  std::snprintf(b, sizeof b,
                "  \"player\": {\"x\": %.2f, \"y\": %.2f, \"z\": %.2f, \"yaw\": %.2f, \"stance\": \"%s\", \"health\": %.0f, \"ammo\": %d, "
                "\"rations\": %d, \"card\": %s, \"suppressor\": %s, \"wall\": %s, \"firstPerson\": %s, \"disarm\": %.2f},\n",
                p_.pos.x, p_.pos.y, p_.pos.z, p_.yaw, stanceName(p_.stance), p_.health, p_.ammo, p_.rations, p_.card ? "true" : "false",
                p_.suppressor ? "true" : "false", p_.wall ? "true" : "false", p_.firstPerson ? "true" : "false", p_.disarm);
  s += b;
  std::snprintf(b, sizeof b, "  \"stats\": {\"time\": %.1f, \"alerts\": %d, \"kills\": %d, \"shots\": %d, \"continues\": %d},\n  \"guards\": [\n",
                stats_.time, stats_.alerts, stats_.kills, stats_.shots, stats_.continues);
  s += b;
  for (size_t i = 0; i < guards_.size(); i++) {
    const Guard& g = guards_[i];
    std::snprintf(b, sizeof b, "    {\"name\": \"%s\", \"state\": \"%s\", \"x\": %.2f, \"y\": %.2f, \"z\": %.2f, \"sees\": %s, \"suspicion\": %.2f}%s\n",
                  g.name.c_str(), stateName(g.state), g.pos.x, g.pos.y, g.pos.z, g.sees ? "true" : "false", g.suspicion, i + 1 < guards_.size() ? "," : "");
    s += b;
  }
  return s + "  ]\n}\n";
}

void Game::debugSkipToPlay() {
  invincible_ = false;
  newMission();
  setMode(Mode::Play);
  stepCamera(10);
}

void Game::debugTeleport(float x, float z, float yawDeg) {
  p_.pos = {x, w_.col.floorAt(x, z, 0.5f).y, z};
  p_.yaw = yawDeg * DEG2RAD;
  p_.wall = false;
  stepCamera(10);
}

void Game::debugSetGuard(const std::string& name, float x, float z, float yawDeg, bool freeze) {
  for (Guard& g : guards_)
    if (g.name == name) {
      g.pos = {x, w_.col.floorAt(x, z, 0.5f).y, z};
      g.yaw = yawDeg * DEG2RAD;
      g.path.clear();
      g.wait = freeze ? 1e6f : 0.5f;
    }
}

void Game::debugRemoveGuards() {
  guards_.clear();
  cams_.clear();
}
