// PSX-style renderer: a 320x240 target, vertex snapping, affine texture mapping,
// per-vertex lighting, fog, ordered dithering down to 15-bit colour, optional CRT.
//
// Frame order: beginScene -> draw* -> endScene -> beginHud -> (2D in 320x240) -> endHud -> present.
#pragma once

#include <vector>

#include "eng/math.hpp"
#include "eng/mesh.hpp"

namespace eng {

struct PointLight {
  Vector3 pos{};
  Vector3 color{1, 1, 1};  // linear intensity, may exceed 1
  float radius = 6;
};

enum class Shade { Baked, Lit, Unlit };
enum class Blend { Opaque, Alpha, Additive, Subtract };

// How geometry reacts when it stands between the camera and the focus point.
enum class Cut {
  None,
  Wall,  // clipped above the cut plane
  Cap,   // lowered onto the cut plane (closes the top of cut walls)
  Xray   // stippled away around the line of view
};

struct DrawParams {
  Shade shade = Shade::Lit;
  Cut cut = Cut::None;
  Blend blend = Blend::Opaque;
  Color tint{255, 255, 255, 255};
  Vector2 uvOffset{0, 0};
  bool doubleSided = false;
};

struct CutPlane {
  float amount = 0;     // 0 = disabled, 1 = full cut
  float southZ = 1e6f;  // walls further south than this are lowered
  float low = 0.9f;     // height kept when cut
};

struct Atmosphere {
  Vector3 fogColor{0.02f, 0.035f, 0.04f};
  float fogNear = 12, fogFar = 34;
  Vector3 ambient{0.30f, 0.34f, 0.38f};
  Color clear{2, 4, 6, 255};
};

class Renderer {
 public:
  static constexpr int W = 320;
  static constexpr int H = 240;

  void init();
  void shutdown();

  void beginScene(const Camera3D& cam, Vector3 focus, const CutPlane& cut, const Atmosphere& atmo);
  void draw(const Mesh& mesh, Texture2D tex, const Matrix& xform, const DrawParams& p = {});
  // Camera-facing sprite, queued and drawn at the end of the scene.
  void sprite(Texture2D tex, Vector3 pos, Vector2 size, Color color, Blend blend, Rectangle src = {0, 0, 1, 1});
  // Free quad in world space, queued like sprites (light shafts, tracers, decals).
  void quad(Texture2D tex, const Vector3 p[4], const Color c[4], Blend blend);
  void line(Vector3 a, Vector3 b, float width, Color color, Blend blend);
  void endScene();

  void beginHud();
  void endHud();
  // Scales the 320x240 image to the window without filtering, keeping 4:3.
  void present();
  // Where the picture sits in the window, and the reverse conversion (taps, clicks).
  Rectangle viewport() const;
  Vector2 toInternal(Vector2 screen) const;

  // Static lights used to shade moving (Shade::Lit) meshes.
  void setLights(std::vector<PointLight> lights) { lights_ = std::move(lights); }
  // Short-lived lights that also affect baked geometry: muzzle flashes, alarms. Cleared every frame.
  void addFlash(const PointLight& l) { flashes_.push_back(l); }
  // Recomputes the lights applied to following Shade::Lit draws.
  void lightObject(Vector3 pos, float fill = 1.0f);

  void setCrt(bool on) { crt_ = on; }
  bool crt() const { return crt_; }
  void setPsx(bool on) { psx_ = on; }
  Vector2 project(Vector3 world, bool* visible = nullptr) const;
  Texture2D white() const { return white_; }
  Image captureInternal() const;

 private:
  Vector3 ambient_{};
  struct Queued {
    Texture2D tex;
    Vector3 p[4];
    Vector2 uv[4];
    Color c[4];
    Blend blend;
    float depth;
  };
  void setBlend(Blend b);

  RenderTexture2D scene_{}, frame_{};
  Shader sh_{}, fx_{}, post_{}, out_{};
  Material mat_{};
  Texture2D white_{};
  Camera3D cam_{};
  Atmosphere atmo_{};
  std::vector<PointLight> lights_, flashes_;
  std::vector<Queued> queue_;
  bool crt_ = false, psx_ = true, ready_ = false;
  struct {
    int shade, cut, ambient, lpos, lcol, fpos, fcol, cutA, cutB, focus, cam, fog, fogColor, snap, uvo, tint;
  } loc_{};
  int fxSnap_ = -1, postPsx_ = -1, outCrt_ = -1;
};

}  // namespace eng
