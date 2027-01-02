#pragma once

#include "engine/engine.hpp"
#include "factory.hpp"

#include <string>
#include <vector>

enum class GameMode { Title, Briefing, Play, Pause, Won, Lost, Continue };

enum class Stance { Stand, Crouch, Crawl };

enum class GuardState { Patrol, Suspicious, Alert, Search, Down };

enum class Phase { Infiltrate, Caution, Alert, Evasion };

struct Player {
  Vector3 pos{};
  float yaw = 0;
  float pitch = 0;
  float health = 100;
  int ammo = 12;
  int rations = 1;
  bool suppressor = false;
  Stance stance = Stance::Stand;
  bool hugging = false;
  Vector3 hugNormal{0, 0, 1};
  float peek = 0;
  bool aiming = false;
  bool firstPerson = false;
  float fireCd = 0;
  float stepTimer = 0;
  float disarm = 0;
  float knockCd = 0;
  bool alive = true;
  float radius = 0.34f;
};

struct Guard {
  std::string id;
  Vector3 pos{};
  float yaw = 0;
  std::vector<Vector3> waypoints;
  int wp = 0;
  float wait = 0;
  GuardState state = GuardState::Patrol;
  float suspicion = 0;
  Vector3 lastKnown{};
  bool hasLast = false;
  float searchTimer = 0;
  float fireCd = 0.4f;
  bool alive = true;
  std::vector<Vector3> path;
  int pathI = 0;
  float repath = 0;
  eng::CharacterRig rig;
  float markerBob = 0;
};

struct Noise {
  Vector3 pos;
  float radius;
};

struct Tracer {
  Vector3 a, b;
  float life;
};

struct BriefPage {
  const char* from;
  const char* text;
};

class Game {
 public:
  void init(bool testMode);
  void shutdown();
  void update(float dt);
  void render();
  void restart(bool keepBriefingSkip);

  GameMode mode() const { return mode_; }
  Phase phase() const { return phase_; }
  const Player& player() const { return player_; }
  const std::vector<Guard>& guards() const { return guards_; }
  int alerts() const { return alertCount_; }
  int kills() const { return kills_; }
  float missionTime() const { return missionTime_; }
  bool testMode() const { return testMode_; }
  bool quitRequested() const { return quit_; }
  eng::Input& input() { return input_; }
  FactoryLevel& level() { return level_; }

  void skipBriefing();
  void setPlayer(float x, float z, float yaw);
  void setGuard(const std::string& id, float x, float z, float yaw);
  void freezeGuard(const std::string& id);
  void teleportToBomb();
  void neutralizeGuards();
  void damage(float n);
  std::string dumpState() const;
  void tickAudio() { audio_.update(); }
  void closeupCamera(bool guard);

 private:
  void buildWorld();
  void resetActors();
  void updateBriefing(float dt);
  void updatePlayer(float dt);
  void updateGuards(float dt);
  void updatePhase(float dt);
  void updatePickups();
  void playerShoot();
  void guardShoot(Guard& g);
  void beginAlert(Guard& g);
  bool guardSees(const Guard& g) const;
  void hear(Guard& g);
  void followPath(Guard& g, float dt, float speed);
  void patrol(Guard& g, float dt);
  void search(Guard& g, float dt, bool sees);
  void emitNoise(Vector3 p, float radius);
  void flash(const char* text);
  void win();
  void lose(const char* reason);
  void drawWorld();
  void drawHud();
  void drawRadar(int x, int y, int size);
  void drawBriefing();
  void drawCodecPortrait(int x, int y, int who);
  void drawTitle();
  bool inCorridor() const;
  eng::AnimState playerAnim() const;
  float stanceHeight() const;
  float eyeHeight() const;

  bool testMode_ = false;
  bool quit_ = false;
  bool closeup_ = false;
  bool closeupGuard_ = false;
  GameMode mode_ = GameMode::Title;
  int overSel_ = 0;
  Phase phase_ = Phase::Infiltrate;
  FactoryLevel level_{};
  Player player_{};
  std::vector<Guard> guards_;
  std::vector<Noise> noises_;
  std::vector<Tracer> tracers_;
  eng::Renderer renderer_;
  eng::CameraRig camera_;
  eng::Input input_;
  eng::Audio audio_;
  eng::CharacterRig playerRig_;
  eng::FixedLoop loop_{60};

  Mesh floorMesh_{}, wallMesh_{}, crateMesh_{}, machineMesh_{}, tankMesh_{}, catwalkMesh_{};
  std::vector<Mesh> wallMeshes_;
  Mesh stairMesh_{}, ventMesh_{}, conveyorMesh_{}, grateMesh_{}, bombMesh_{}, lampMesh_{};
  Mesh railMesh_{}, markerQ_{}, markerE_{}, shadowMesh_{}, pickupAmmo_{}, pickupRation_{}, pickupSupp_{};
  Mesh ceilLampMesh_{}, pipeMesh_{}, lightPool_{};
  Texture2D floorTex_{}, wallTex_{}, crateTex_{}, metalTex_{}, hazardTex_{}, grateTex_{}, whiteTex_{};
  Texture2D portraitControl_{}, portraitAgent_{};

  int briefingIndex_ = 0;
  float briefingChars_ = 0;
  float timeLeft_ = 8 * 60;
  float missionTime_ = 0;
  float phaseTimer_ = 0;
  int alertCount_ = 0;
  int kills_ = 0;
  std::string message_;
  float messageTimer_ = 0;
  std::string loseReason_;
  int pauseSel_ = 0;
  float bombBlink_ = 0;
  bool muted_ = false;
  float radarSweep_ = 0;
  int continues_ = 0;
};
