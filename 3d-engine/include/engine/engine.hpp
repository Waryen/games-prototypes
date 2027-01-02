#pragma once

#include "raylib.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace eng {

constexpr float PI_F = 3.14159265358979323846f;
constexpr float TAU_F = PI_F * 2.0f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float wrapAngle(float a) {
  while (a > PI_F) a -= TAU_F;
  while (a < -PI_F) a += TAU_F;
  return a;
}
inline float angleLerp(float a, float b, float t) { return wrapAngle(a + wrapAngle(b - a) * t); }
inline float dist2xz(float x0, float z0, float x1, float z1) {
  float dx = x1 - x0, dz = z1 - z0;
  return dx * dx + dz * dz;
}
inline float distxz(float x0, float z0, float x1, float z1) { return std::sqrt(dist2xz(x0, z0, x1, z1)); }
inline float yawFromDir(float x, float z) { return std::atan2(x, z); }
inline Vector3 v3(float x, float y, float z) { return Vector3{x, y, z}; }
inline Vector3 vadd(Vector3 a, Vector3 b) { return Vector3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vector3 vsub(Vector3 a, Vector3 b) { return Vector3{a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vector3 vscale(Vector3 a, float s) { return Vector3{a.x * s, a.y * s, a.z * s}; }
inline float vdot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float vlen(Vector3 a) { return std::sqrt(vdot(a, a)); }
inline Vector3 vnorm(Vector3 a) {
  float l = vlen(a);
  return l > 1e-6f ? vscale(a, 1.0f / l) : Vector3{0, 1, 0};
}
inline Vector3 vlerp(Vector3 a, Vector3 b, float t) {
  return Vector3{lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t)};
}

struct AABB {
  Vector3 min;
  Vector3 max;
};

inline AABB aabbFromCenter(float x, float y, float z, float w, float h, float d) {
  return AABB{Vector3{x - w * 0.5f, y - h * 0.5f, z - d * 0.5f},
              Vector3{x + w * 0.5f, y + h * 0.5f, z + d * 0.5f}};
}
inline AABB aabbFromMinSize(float x, float y, float z, float w, float h, float d) {
  return AABB{Vector3{x, y, z}, Vector3{x + w, y + h, z + d}};
}

// ---------- mesh ----------
struct MeshBuilder {
  std::vector<float> positions;
  std::vector<float> normals;
  std::vector<float> uvs;
  std::vector<unsigned char> colors;
  std::vector<unsigned short> indices;
};

void mbClear(MeshBuilder& b);
void mbFace(MeshBuilder& b, const Vector3 verts[4], Vector3 normal, Color color, float uScale = 1.0f);
void mbTri(MeshBuilder& b, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 normal, Color color);
void mbBox(MeshBuilder& b, Vector3 center, Vector3 size, Color color, float uvScale = 1.0f);
void mbPlane(MeshBuilder& b, Vector3 center, float w, float d, Color color, float uvScale = 1.0f);
void mbCylinder(MeshBuilder& b, Vector3 center, float radius, float height, int segs, Color color);
void mbCone(MeshBuilder& b, Vector3 base, float radius, float height, int segs, Color color);
Mesh mbUpload(MeshBuilder& b);

Mesh makeBox(float w, float h, float d, Color color, float uvScale = 1.0f);
Mesh makePlane(float w, float d, Color color, float uvScale = 1.0f);
Mesh makeCylinder(float radius, float height, int segs, Color color);
Mesh makeMarker();

// ---------- textures ----------
Texture2D texFromImage(Image img, bool repeat = true);
Texture2D makeNoiseTex(int size, Color base, float variance, unsigned seed);
Texture2D makeConcreteTex(int size, unsigned seed);
Texture2D makeRustMetalTex(int size, unsigned seed);
Texture2D makeCrateTex(int size, unsigned seed);
Texture2D makeHazardTex(int size);
Texture2D makeFloorTex(int size, unsigned seed);
Texture2D makeGrateTex(int size);
Texture2D makeCamoTex(int size, Color a, Color b, unsigned seed);
Texture2D makeWhiteTex();

// ---------- collision ----------
struct RayHit {
  bool hit = false;
  float dist = 0;
  Vector3 point{};
  Vector3 normal{};
  int index = -1;
};

struct WallNear {
  float dist = 1e9f;
  Vector3 normal{0, 0, 1};
  int index = -1;
};

bool pointInAABB(Vector3 p, const AABB& box);
bool segmentHitsAABB(Vector3 a, Vector3 b, const AABB& box);
bool lineOfSight(Vector3 a, Vector3 b, const std::vector<AABB>& boxes);
RayHit raycastAABBs(Vector3 origin, Vector3 dir, float maxDist, const std::vector<AABB>& boxes);
bool inVisionCone(Vector3 origin, float yaw, Vector3 target, float range, float halfFov);
WallNear nearestWall(Vector3 p, const std::vector<AABB>& boxes);
Vector3 resolveCapsuleAABBs(Vector3 pos, float radius, float height, const std::vector<AABB>& boxes, int iterations = 4);
float groundHeight(float x, float z, float feetY, const std::vector<AABB>& platforms, float maxStep = 0.55f);
bool ceilingBlocks(Vector3 pos, float radius, float height, const std::vector<AABB>& ceilings);

// ---------- navigation ----------
class NavGrid {
 public:
  void build(float originX, float originZ, int cols, int rows, float cell, const std::vector<AABB>& blockers,
             float agentRadius);
  bool walkable(int c, int r) const;
  bool worldToCell(float x, float z, int& c, int& r) const;
  Vector3 cellCenter(int c, int r) const;
  std::vector<Vector3> findPath(Vector3 from, Vector3 to) const;
  int cols() const { return cols_; }
  int rows() const { return rows_; }

 private:
  float originX_ = 0, originZ_ = 0, cell_ = 1;
  int cols_ = 0, rows_ = 0;
  std::vector<uint8_t> blocked_;
};

// ---------- scene ----------
struct Entity {
  Mesh mesh{};
  Texture2D texture{};
  Vector3 position{0, 0, 0};
  Vector3 scale{1, 1, 1};
  float yaw = 0, pitch = 0, roll = 0;
  Color tint{255, 255, 255, 255};
  bool visible = true;
  bool unlit = false;
  bool hasMesh = false;
  std::string name;
};

class Scene {
 public:
  Entity& add(const Entity& e);
  void clear();
  std::vector<Entity> entities;
};

// ---------- camera ----------
class CameraRig {
 public:
  Camera3D cam{};
  CameraRig();
  void snapHigh(Vector3 focus);
  void followHigh(Vector3 focus, float dt, float lag = 7.5f);
  void followClose(Vector3 focus, float dt, float lag = 8.0f);
  void wallHugView(Vector3 focus, Vector3 wallNormal, float peek, float dt);
  void corridorView(Vector3 focus, float yaw, float dt);
  void firstPerson(Vector3 eye, float yaw, float pitch);
  void setRoomShot(Vector3 pos, Vector3 target, float dt, float lag = 4.0f);
};

// ---------- renderer ----------
struct RenderSettings {
  int internalW = 320;
  int internalH = 240;
  bool psx = true;
  bool crt = false;
  Color clear{18, 20, 22, 255};
  Vector3 fogColor{0.10f, 0.11f, 0.12f};
  float fogNear = 10.0f;
  float fogFar = 28.0f;
  Vector3 ambient{0.28f, 0.30f, 0.32f};
  Vector3 lightDir{0.35f, 0.85f, 0.40f};
};

class Renderer {
 public:
  void init(const RenderSettings& settings);
  void shutdown();
  void beginScene(const Camera3D& cam);
  void drawEntity(const Entity& e);
  void drawMeshXform(Mesh mesh, Texture2D tex, Matrix xform, Color tint, bool unlit);
  void endScene();
  void present();
  void setCrt(bool on) { settings_.crt = on; }
  bool crt() const { return settings_.crt; }
  RenderSettings& settings() { return settings_; }
  int internalW() const { return settings_.internalW; }
  int internalH() const { return settings_.internalH; }
  Image capturePresented();

 private:
  RenderSettings settings_{};
  RenderTexture2D target_{};
  Shader scene_{};
  Shader blit_{};
  Texture2D white_{};
  Material material_{};
  int locSnap_ = -1, locSnapRes_ = -1, locLight_ = -1, locAmbient_ = -1;
  int locFogNear_ = -1, locFogFar_ = -1, locFogColor_ = -1, locCam_ = -1, locDither_ = -1, locUnlit_ = -1;
  int locCrt_ = -1;
  bool ready_ = false;
};

// ---------- animation ----------
enum class AnimState { Idle, Walk, Run, Crouch, Crawl, Aim, Shoot, Hit, Death, WallHug, Look, Yawn };
enum class CharacterRole { Operative, Guard };

struct CharacterPalette {
  Color suit{40, 70, 110, 255};
  Color skin{198, 156, 122, 255};
  Color accent{22, 24, 30, 255};
  Color boot{18, 18, 20, 255};
  Color vest{50, 58, 40, 255};
};

class CharacterRig {
 public:
  void build(const CharacterPalette& pal, CharacterRole role = CharacterRole::Operative);
  void unload();
  void update(float dt, AnimState state, float moveSpeed);
  void draw(Renderer& renderer, Vector3 feet, float yaw, bool visible = true, float scale = 1.0f);
  float height() const { return height_; }
  int triangleCount() const { return tris_; }

 private:
  CharacterPalette pal_{};
  CharacterRole role_ = CharacterRole::Operative;
  Mesh pelvis_{}, torso_{}, neck_{}, head_{}, upperArm_{}, forearm_{}, hand_{};
  Mesh thigh_{}, shin_{}, boot_{}, joint_{}, bandana_{}, tail_{}, strap_{}, pouch_{}, holster_{};
  Mesh helmet_{}, goggle_{}, vest_{}, rifle_{}, pistol_{};
  Texture2D suitTex_{}, faceTex_{}, gearTex_{};
  float time_ = 0;
  float height_ = 1.72f;
  float idlePhase_ = 0;
  AnimState state_ = AnimState::Idle;
  float deathT_ = 0;
  float shootT_ = 0;
  float hitT_ = 0;
  int tris_ = 0;
};

// ---------- audio ----------
enum class Sfx {
  Footstep,
  FootstepMetal,
  FootstepCrouch,
  Gunshot,
  GunshotSuppressed,
  Hit,
  Alert,
  Suspicious,
  Codec,
  Confirm,
  Pickup,
  Disarm,
  Explosion,
  Knock,
  Empty,
  Reload,
  CodecRing,
  Yawn
};

enum class MusicTrack { None, Infiltration, Caution, Alert, Evasion };

class Audio {
 public:
  void init();
  void shutdown();
  void play(Sfx s, float volume = 1.0f);
  void setMusic(MusicTrack track);
  void update();
  void setMuted(bool muted);
  bool muted() const { return muted_; }

 private:
  bool ready_ = false;
  bool muted_ = false;
  MusicTrack current_ = MusicTrack::None;
  Sound sfx_[(int)Sfx::Yawn + 1]{};
  Music music_[(int)MusicTrack::Evasion + 1]{};
  bool musicLoaded_[(int)MusicTrack::Evasion + 1]{};
  std::vector<unsigned char> musicWav_[(int)MusicTrack::Evasion + 1];
};

// ---------- input ----------
class Input {
 public:
  void beginFrame();
  void endFrame();
  void injectDown(int key, bool down);
  void injectPress(int key);
  bool down(int key) const;
  bool pressed(int key) const;
  Vector2 moveAxis() const;
  Vector2 lookAxis() const;
  bool usingGamepad() const { return gamepad_; }
  void setVirtual(bool on) { virtual_ = on; }

 private:
  bool virtual_ = false;
  bool gamepad_ = false;
  bool vDown_[512]{};
  bool vPressed_[512]{};
  bool pressed_[512]{};
};

// ---------- HUD ----------
void hudInit();
void hudShutdown();
void hudRect(int x, int y, int w, int h, Color c);
void hudRectLines(int x, int y, int w, int h, Color c);
void hudText(const char* text, int x, int y, int size, Color c);
int hudTextWidth(const char* text, int size);
void hudTextCenter(const char* text, int cx, int y, int size, Color c);
int hudWrap(const char* text, int x, int y, int maxW, int size, int lineH, Color c);

// ---------- level data ----------
struct LevelCell {
  char ch = '.';
};

struct ParsedLevel {
  int cols = 0;
  int rows = 0;
  std::vector<std::string> rowsText;
  char at(int c, int r) const;
};

ParsedLevel parseLevelMap(const std::vector<std::string>& rows);

// ---------- loop ----------
class FixedLoop {
 public:
  explicit FixedLoop(float hz = 60.0f) : step_(1.0f / hz) {}
  template <typename UpdateFn>
  void consume(float frameDt, UpdateFn&& update) {
    if (frameDt > 0.1f) frameDt = 0.1f;
    acc_ += frameDt;
    int steps = 0;
    while (acc_ >= step_ && steps < 5) {
      update(step_);
      acc_ -= step_;
      steps++;
    }
    alpha_ = acc_ / step_;
  }
  float alpha() const { return alpha_; }
  float step() const { return step_; }

 private:
  float step_;
  float acc_ = 0;
  float alpha_ = 0;
};

}  // namespace eng
