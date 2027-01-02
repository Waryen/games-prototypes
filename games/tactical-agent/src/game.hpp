// Tactical Agent: state machine, player, guards and presentation.
#pragma once

#include <string>
#include <vector>

#include "eng/engine.hpp"
#include "portraits.hpp"
#include "sounds.hpp"
#include "world.hpp"

enum Action {
  ActUp, ActDown, ActLeft, ActRight, ActWalk, ActCrouch, ActFire, ActUse, ActKnock, ActView, ActPause, ActRestart, ActRation, ActBox,
  ActOk, ActMute, ActCrt, ActFullscreen
};

enum class Mode { Title, Briefing, Intro, Play, Pause, Dying, GameOver, Win, Stats };
enum class Phase { Infiltration, Alert, Evasion, Caution };
enum class Stance { Stand, Crouch, Prone };

struct Player {
  Vector3 pos{};
  float yaw = 0;
  float speed = 0;
  float health = 100;
  int ammo = 12, rations = 1;
  bool suppressor = false, card = false, hasBox = false, boxOn = false;
  Stance stance = Stance::Stand;
  bool wall = false, corner = false;
  Vector3 wallNormal{};
  float wallSide = 1, wallPush = 0;
  bool firstPerson = false;
  float fpYaw = 0, fpPitch = 0;
  float aim = 0, cooldown = 0, knock = 0, hurt = 0, disarm = 0, choke = 0;
  int chokeTarget = -1;
  bool disarming = false;
  bool inDuct = false, carry = false;  // carry: the held key keeps the heading when the view changes
  eng::Animator anim;
  float height() const { return stance == Stance::Stand ? 1.72f : stance == Stance::Crouch ? 1.1f : 0.5f; }
};

enum class GuardState { Patrol, Curious, Investigate, Attack, Search, Return, Leave, Choked, Dead };

struct Guard {
  int spawn = -1;  // index in World::guards, -1 for reinforcements
  std::string name;
  Vector3 pos{};
  float yaw = 0, speed = 0, health = 100;
  GuardState state = GuardState::Patrol;
  float stateTime = 0;
  size_t wp = 0;
  float wait = 0;
  std::vector<Vector3> path;
  size_t pathIdx = 0;
  float repath = 0;
  Vector3 goal{};       // where path leads
  Vector3 interest{};   // what attracted attention
  float suspicion = 0;  // 0..1
  bool sees = false;
  float look = 0;       // head yaw offset
  char mark = 0;        // '?' or '!'
  float markTime = 0;
  float delay = 0;      // reaction before acting
  int burst = 0;
  float fireTimer = 0;
  bool running = false;
  bool started = false;  // has left the spawn point
  bool found = false;   // body already reported
  float stuck = 0;
  eng::Animator anim;
  bool active() const { return state != GuardState::Dead && state != GuardState::Choked; }
};

struct SecurityCam {
  CameraSpawn spawn;
  float yaw = 0, t = 0, suspicion = 0;
  bool alive = true, sees = false;
};

struct Item {
  ItemType type;
  Vector3 pos{};
  bool taken = false;
  float life = -1;  // dropped items expire
};

struct Stats {
  float time = 0;
  int alerts = 0, kills = 0, shots = 0, hits = 0, rations = 0, continues = 0, cameras = 0;
  float damage = 0;
};

struct Particle {
  Vector3 pos, vel;
  float life, maxLife, size, grow, gravity;
  Color color;
  Texture2D tex;
  eng::Blend blend;
};
struct Tracer {
  Vector3 a, b;
  float life;
};

class Game {
 public:
  struct Options {
    bool audio = true;
    bool touch = false;
    std::string levelFile;  // empty = built-in level
  };
  bool init(const Options& opt, std::string& error);
  void shutdown();
  void step(float dt);  // fixed simulation step
  void poll(float dt);  // reads the inputs, once per rendered frame
  void draw();          // renders one frame to the window
  void suspend();       // the application goes to the background
  bool wantsQuit() const { return quit_; }
  eng::Input& input() { return input_; }
  eng::Renderer& renderer() { return r_; }
  // On-screen controls and texts for a touch screen.
  void enableTouch(bool on);
  eng::TouchControls& touch() { return touch_; }

  // --- hooks used by the end-to-end test harness
  std::string stateJson() const;
  double query(const std::string& key) const;  // numeric view of the state, NaN when unknown
  std::string queryText(const std::string& key) const;
  void debugTeleport(float x, float z, float yawDeg);
  void debugSkipToPlay();
  void debugSetGuard(const std::string& name, float x, float z, float yawDeg, bool freeze);
  void debugRemoveGuards();
  void debugInvincible(bool on) { invincible_ = on; }
  void debugMissionTime(float t) { timeLeft_ = t; }
  void debugGiveBox() { p_.hasBox = true; }
  bool exportIcon(const std::string& file) const;
  Image debugScreen();  // the whole window, controls included
  const World& world() const { return w_; }
  const Player& player() const { return p_; }

 private:
  // flow (game.cpp)
  void setMode(Mode m);
  void newMission();
  void resetActors();
  void continueMission();
  void saveCheckpoint(const Checkpoint& c);
  void stepMenus(float dt);
  void stepPlay(float dt);
  void stepWorldEvents();
  void notice(const std::string& s, float time = 2.6f);
  void radio(const std::string& who, const std::string& text);
  void die(const std::string& cause);
  void win();
  void updateMusic();

  // touch screen (touch_ui.cpp)
  void layoutTouch();
  void stepTouch();
  void drawTouch();
  Rectangle menuRow(int i) const;
  bool lastPage() const;
  const char* useKey() const { return touchOn_ ? "AGIR" : "E"; }

  // player (player.cpp)
  void stepPlayer(float dt);
  void movePlayer(float dt);
  void tryWall(float dt, Vector3 wish);
  void stepInteract(float dt);
  void fire();
  void stepItems(float dt);
  void stepCamera(float dt);
  void hurtPlayer(float dmg, Vector3 from);
  Vector3 playerEye() const;
  int chokeCandidate() const;

  // guards (guards.cpp)
  void stepGuards(float dt);
  void stepGuard(Guard& g, float dt);
  void stepCameras(float dt);
  void stepPhase(float dt);
  bool canSee(Vector3 eye, float yaw, float range, float half, float* dist) const;
  void raiseAlert(Vector3 at, const Guard* by);
  void startEvasion(Vector3 at);
  void noise(Vector3 pos, float radius, bool gunshot = false);
  void setState(Guard& g, GuardState s);
  void setMark(Guard& g, char m);
  bool moveAlong(Guard& g, Vector3 goal, float speed, float dt);  // true when arrived
  void face(Guard& g, float yaw, float rate, float dt);
  void killGuard(Guard& g, bool fromBehind);
  void spawnReinforcements();
  float visionRange() const;
  float visionHalf() const;

  // presentation (draw.cpp, hud.cpp)
  void drawWorld();
  void drawActors();
  void drawItems();
  void stepFx(float dt);
  void spawnImpact(Vector3 p, Vector3 n, bool blood);
  void drawHud();
  void drawRadar(int x, int y, int size);
  void drawMarks();
  void drawTitle();
  void drawCodec();
  void drawPause();
  void drawGameOver();
  void drawStats();
  void drawIntroText();
  std::string rank() const;

  eng::Renderer r_;
  eng::Input input_;
  eng::TouchControls touch_;
  bool touchOn_ = false, touchNarrow_ = false, padInUse_ = false;
  Image* grab_ = nullptr;
  Assets a_;
  World w_;
  SoundBank snd_;
  Portraits faces_;
  eng::CharacterModel agentModel_, guardModel_, eliteModel_;
  Mesh itemMesh_[5]{}, boxMesh_{}, camMesh_{}, camArm_{};
  eng::CameraRig rig_;
  eng::Rng rng_{20261};

  Mode mode_ = Mode::Title;
  float modeTime_ = 0, time_ = 0;
  bool quit_ = false, invincible_ = false;
  int menu_ = 0;

  Player p_;
  std::vector<Guard> guards_;
  std::vector<SecurityCam> cams_;
  std::vector<Item> items_;
  std::vector<Particle> parts_;
  std::vector<Tracer> tracers_;
  Stats stats_;

  Phase phase_ = Phase::Infiltration;
  float counter_ = 0;  // 99.99 -> 0
  Vector3 lastKnown_{};
  int reinforced_ = 0;
  float reinforceTimer_ = 0;
  float timeLeft_ = 0;

  struct Save {
    Checkpoint at;
    Player p;
    std::vector<Item> items;
    std::vector<bool> doorLocked;
    float timeLeft = 0;
  } save_;

  // briefing
  size_t page_ = 0;
  float chars_ = 0;
  float blink_ = 0;

  std::string notice_, cause_;
  float noticeTime_ = 0;
  std::string radioWho_, radioText_;
  float radioTime_ = 0;
  std::vector<std::pair<std::string, std::string>> radioQueue_;
  std::vector<std::string> visited_;
  int room_ = -1;
  float roomTime_ = 99;
  float cutSouth_ = 1e6f, cutLow_ = 0.45f;
  float pain_ = 0, shownHealth_ = 100;
  Vector3 camAim_{};
  float camDist_ = 11.5f, camPitch_ = 56;
  float deathFade_ = 0;
};
