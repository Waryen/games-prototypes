#include "eng/renderer.hpp"

#include <algorithm>
#include <string>

#include "rlgl.h"

namespace eng {
namespace {

// The shaders below are written once for OpenGL 3.3 and OpenGL ES 3.0 (phones); these
// prologues hide the differences. ES has no `noperspective`, so affine interpolation is
// rebuilt there: v * w and w interpolate so that their ratio is linear on the screen.
#if defined(GRAPHICS_API_OPENGL_ES3)
const char* kVsHead = R"(#version 300 es
precision highp float;
precision highp int;
out float vW;
#define AFFINE
#define AFFINE_BEGIN(w) vW = (w)
#define TO_AFFINE(v) v *= vW
)";
const char* kFsHead = R"(#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
in float vW;
#define AFFINE
#define FROM_AFFINE(v) ((v) / vW)
)";
#else
const char* kVsHead = R"(#version 330
#define AFFINE noperspective
#define AFFINE_BEGIN(w)
#define TO_AFFINE(v)
)";
const char* kFsHead = R"(#version 330
#define AFFINE noperspective
#define FROM_AFFINE(v) (v)
)";
#endif

const char* kSceneVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform int uShade;
uniform int uCut;
uniform vec3 uAmbient;
uniform vec4 uLightPos[4];
uniform vec3 uLightCol[4];
uniform vec4 uFlashPos[3];
uniform vec3 uFlashCol[3];
uniform vec4 uCutA;   // southZ, low, amount, -
uniform vec3 uFocus;
uniform vec3 uCam;
uniform vec2 uFog;
uniform vec2 uSnap;   // half resolution, 0 = off
uniform vec2 uUvOffset;
AFFINE out vec2 vUv;   // affine mapping: the PSX had no perspective correction
AFFINE out vec4 vCol;
AFFINE out float vFog;
out vec3 vWorld;

float cutHeight(vec2 w) {
  float room = smoothstep(uCutA.x - 0.3, uCutA.x - 0.02, w.y);
  float dz = w.y - uFocus.z, dx = abs(w.x - uFocus.x);
  float near = smoothstep(0.2, 0.8, dz) * (1.0 - smoothstep(3.0, 6.0, dx)) * (1.0 - smoothstep(4.0, 7.0, dz));
  return mix(7.0, uCutA.y, max(room, near) * uCutA.z);
}
vec3 pointLight(vec4 lp, vec3 lc, vec3 p, vec3 n, float wrap) {
  vec3 d = lp.xyz - p;
  float l = length(d);
  float att = clamp(1.0 - l / max(lp.w, 0.01), 0.0, 1.0);
  return lc * att * att * max((dot(n, d / max(l, 0.01)) + wrap) / (1.0 + wrap), 0.0);
}
void main() {
  vec4 w = matModel * vec4(vertexPosition, 1.0);
  vec4 clip;
  if (uCut == 2) {
    float h = cutHeight(w.xz);
    w.y = min(w.y, h);
    vec4 local = vec4(vertexPosition, 1.0);
    local.y = w.y;             // caps are only used with identity transforms
    clip = mvp * local;
  } else clip = mvp * vec4(vertexPosition, 1.0);
  vec3 n = normalize(mat3(matModel) * vertexNormal);
  vec3 light = vec3(1.0);
  if (uShade == 1) {
    light = uAmbient * (0.75 + 0.25 * n.y);
    for (int i = 0; i < 4; i++) light += pointLight(uLightPos[i], uLightCol[i], w.xyz, n, 0.35);
  }
  if (uShade != 2)
    for (int i = 0; i < 3; i++) light += pointLight(uFlashPos[i], uFlashCol[i], w.xyz, n, 0.5);
  vCol = vec4(vertexColor.rgb * light, vertexColor.a);
  vUv = vertexTexCoord + uUvOffset;
  vFog = clamp((distance(w.xyz, uCam) - uFog.x) / (uFog.y - uFog.x), 0.0, 1.0);
  vWorld = w.xyz;
  AFFINE_BEGIN(clip.w);
  TO_AFFINE(vUv);
  TO_AFFINE(vCol);
  TO_AFFINE(vFog);
  if (uSnap.x > 0.0 && clip.w > 0.0) clip.xy = floor(clip.xy / clip.w * uSnap + 0.5) / uSnap * clip.w;
  gl_Position = clip;
}
)";

const char* kSceneFs = R"(
AFFINE in vec2 vUv;
AFFINE in vec4 vCol;
AFFINE in float vFog;
in vec3 vWorld;
uniform sampler2D texture0;
uniform vec4 uTint;
uniform int uShade;
uniform int uCut;
uniform vec4 uCutA;
uniform vec3 uFocus;
uniform vec3 uCam;
uniform vec3 uFogColor;
out vec4 finalColor;

float cutHeight(vec2 w) {
  float room = smoothstep(uCutA.x - 0.3, uCutA.x - 0.02, w.y);
  float dz = w.y - uFocus.z, dx = abs(w.x - uFocus.x);
  float near = smoothstep(0.2, 0.8, dz) * (1.0 - smoothstep(3.0, 6.0, dx)) * (1.0 - smoothstep(4.0, 7.0, dz));
  return mix(7.0, uCutA.y, max(room, near) * uCutA.z);
}
void main() {
  if (uCut == 1 && vWorld.y > cutHeight(vWorld.xz)) discard;
  if (uCut == 3 && uCutA.z > 0.01 && vWorld.y > uFocus.y + 0.6) {
    vec3 a = uFocus + vec3(0.0, 0.8, 0.0);
    vec3 d = uCam - a;
    float t = clamp(dot(vWorld - a, d) / dot(d, d), 0.0, 1.0);
    float r = distance(vWorld, a + d * t) / max(uCutA.z, 0.01);
    ivec2 px = ivec2(gl_FragCoord.xy);
    if (t > 0.03 && (r < 0.9 || (r < 1.7 && ((px.x + px.y) & 1) == 0))) discard;
  }
  vec4 t = texture(texture0, FROM_AFFINE(vUv));
  vec4 col = FROM_AFFINE(vCol);
  float a = t.a * col.a * uTint.a;
  if (a < 0.02 || (t.a < 0.35 && uTint.a > 0.99 && col.a > 0.99)) discard;
  vec3 c = t.rgb * col.rgb * 2.0 * uTint.rgb;   // 128 is neutral, as on the PSX GPU
  c = mix(min(c, vec3(1.0)), uFogColor, FROM_AFFINE(vFog));
  finalColor = vec4(c, a);
}
)";

const char* kFxVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform vec2 uSnap;
AFFINE out vec2 vUv;
AFFINE out vec4 vCol;
void main() {
  vec4 clip = mvp * vec4(vertexPosition, 1.0);
  if (uSnap.x > 0.0 && clip.w > 0.0) clip.xy = floor(clip.xy / clip.w * uSnap + 0.5) / uSnap * clip.w;
  vUv = vertexTexCoord;
  vCol = vertexColor;
  AFFINE_BEGIN(clip.w);
  TO_AFFINE(vUv);
  TO_AFFINE(vCol);
  gl_Position = clip;
}
)";

const char* kFxFs = R"(
AFFINE in vec2 vUv;
AFFINE in vec4 vCol;
uniform sampler2D texture0;
out vec4 finalColor;
void main() {
  vec4 c = texture(texture0, FROM_AFFINE(vUv)) * FROM_AFFINE(vCol);
  if (c.a < 0.01) discard;
  finalColor = c;
}
)";

const char* kQuadVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec2 vUv;
out vec4 vCol;
void main() {
  vUv = vertexTexCoord;
  vCol = vertexColor;
  AFFINE_BEGIN(1.0);
  gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

// The dither matrix and the truncation to 5 bits are the ones of the PSX GPU.
const char* kPostFs = R"(
in vec2 vUv;
in vec4 vCol;
uniform sampler2D texture0;
uniform float uPsx;
out vec4 finalColor;
const float M[16] = float[16](-4., 0., -3., 1., 2., -2., 3., -1., -3., 1., -4., 0., 3., -1., 2., -2.);
void main() {
  vec3 c = texture(texture0, vUv).rgb;
  if (uPsx > 0.5) {
    ivec2 p = ivec2(gl_FragCoord.xy) & 3;
    vec3 v = clamp(c * 255.0 + M[p.y * 4 + p.x], 0.0, 255.0);
    c = floor(v / 8.0) / 31.0;
  }
  finalColor = vec4(c, 1.0);
}
)";

const char* kOutFs = R"(
in vec2 vUv;
in vec4 vCol;
uniform sampler2D texture0;
uniform float uCrt;
out vec4 finalColor;
void main() {
  vec2 uv = vUv;
  if (uCrt > 0.5) {
    vec2 q = uv * 2.0 - 1.0;
    q *= 1.0 + vec2(0.022, 0.030) * (q.yx * q.yx);
    uv = q * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) { finalColor = vec4(0, 0, 0, 1); return; }
    vec2 px = vec2(1.0 / 320.0, 0.0);
    vec3 c = texture(texture0, uv).rgb;
    c = c * 0.62 + 0.19 * (texture(texture0, uv + px * 0.6).rgb + texture(texture0, uv - px * 0.6).rgb);
    float s = fract(uv.y * 240.0);
    c *= 0.72 + 0.42 * sin(s * 3.14159);
    float m = mod(gl_FragCoord.x, 3.0);
    c *= vec3(m < 1.0 ? 1.08 : 0.93, m >= 1.0 && m < 2.0 ? 1.08 : 0.93, m >= 2.0 ? 1.08 : 0.93);
    c *= 1.0 - 0.28 * dot(q * 0.7, q * 0.7);
    finalColor = vec4(c * 1.12, 1.0);
    return;
  }
  finalColor = vec4(texture(texture0, uv).rgb, 1.0);
}
)";

}  // namespace

void Renderer::init() {
  scene_ = LoadRenderTexture(W, H);
  frame_ = LoadRenderTexture(W, H);
  SetTextureFilter(scene_.texture, TEXTURE_FILTER_POINT);
  SetTextureFilter(frame_.texture, TEXTURE_FILTER_POINT);
  SetTextureWrap(frame_.texture, TEXTURE_WRAP_CLAMP);
  auto program = [](const char* vs, const char* fs) {
    return LoadShaderFromMemory((std::string(kVsHead) + vs).c_str(), (std::string(kFsHead) + fs).c_str());
  };
  sh_ = program(kSceneVs, kSceneFs);
  fx_ = program(kFxVs, kFxFs);
  post_ = program(kQuadVs, kPostFs);
  out_ = program(kQuadVs, kOutFs);
  auto L = [&](const char* n) { return GetShaderLocation(sh_, n); };
  loc_ = {L("uShade"),    L("uCut"),      L("uAmbient"), L("uLightPos"), L("uLightCol"), L("uFlashPos"),
          L("uFlashCol"), L("uCutA"),     -1,            L("uFocus"),    L("uCam"),      L("uFog"),
          L("uFogColor"), L("uSnap"),     L("uUvOffset"), L("uTint")};
  fxSnap_ = GetShaderLocation(fx_, "uSnap");
  postPsx_ = GetShaderLocation(post_, "uPsx");
  outCrt_ = GetShaderLocation(out_, "uCrt");
  Image w = GenImageColor(2, 2, WHITE);
  white_ = LoadTextureFromImage(w);
  UnloadImage(w);
  mat_ = LoadMaterialDefault();
  mat_.shader = sh_;
  ready_ = true;
}

void Renderer::shutdown() {
  if (!ready_) return;
  UnloadRenderTexture(scene_);
  UnloadRenderTexture(frame_);
  UnloadShader(fx_);
  UnloadShader(post_);
  UnloadShader(out_);
  UnloadTexture(white_);
  mat_.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
  UnloadMaterial(mat_);  // also releases the scene shader
  ready_ = false;
}

void Renderer::beginScene(const Camera3D& cam, Vector3 focus, const CutPlane& cut, const Atmosphere& atmo) {
  cam_ = cam;
  atmo_ = atmo;
  queue_.clear();
  BeginTextureMode(scene_);
  ClearBackground(atmo.clear);
  rlSetClipPlanes(0.08, 120.0);
  BeginMode3D(cam);

  float cutA[4] = {cut.southZ, cut.low, cut.amount, 0};
  float snap[2] = {psx_ ? W * 0.5f : 0.0f, psx_ ? H * 0.5f : 0.0f};
  float fog[2] = {atmo.fogNear, atmo.fogFar};
  SetShaderValue(sh_, loc_.cutA, cutA, SHADER_UNIFORM_VEC4);
  SetShaderValue(sh_, loc_.focus, &focus, SHADER_UNIFORM_VEC3);
  SetShaderValue(sh_, loc_.cam, &cam.position, SHADER_UNIFORM_VEC3);
  SetShaderValue(sh_, loc_.fog, fog, SHADER_UNIFORM_VEC2);
  SetShaderValue(sh_, loc_.fogColor, &atmo.fogColor, SHADER_UNIFORM_VEC3);
  SetShaderValue(sh_, loc_.snap, snap, SHADER_UNIFORM_VEC2);
  ambient_ = atmo.ambient;
  SetShaderValue(sh_, loc_.ambient, &atmo.ambient, SHADER_UNIFORM_VEC3);
  SetShaderValue(fx_, fxSnap_, snap, SHADER_UNIFORM_VEC2);

  float fp[12] = {}, fc[9] = {};
  std::sort(flashes_.begin(), flashes_.end(), [&](const PointLight& a, const PointLight& b) {
    return Vector3DistanceSqr(a.pos, focus) < Vector3DistanceSqr(b.pos, focus);
  });
  for (size_t i = 0; i < flashes_.size() && i < 3; i++) {
    const PointLight& l = flashes_[i];
    float p[4] = {l.pos.x, l.pos.y, l.pos.z, l.radius}, c[3] = {l.color.x, l.color.y, l.color.z};
    std::copy(p, p + 4, fp + i * 4);
    std::copy(c, c + 3, fc + i * 3);
  }
  SetShaderValueV(sh_, loc_.fpos, fp, SHADER_UNIFORM_VEC4, 3);
  SetShaderValueV(sh_, loc_.fcol, fc, SHADER_UNIFORM_VEC3, 3);
  flashes_.clear();
  lightObject(focus);
}

void Renderer::lightObject(Vector3 pos, float fill) {
  Vector3 amb = ambient_ * fill;
  SetShaderValue(sh_, loc_.ambient, &amb, SHADER_UNIFORM_VEC3);
  struct Pick {
    const PointLight* l;
    float w;
  };
  Pick best[4] = {};
  for (const PointLight& l : lights_) {
    float d = Vector3Distance(l.pos, pos);
    if (d >= l.radius) continue;
    float a = 1.0f - d / l.radius;
    Pick p{&l, a * a * (l.color.x + l.color.y + l.color.z)};
    for (Pick& b : best)
      if (p.w > b.w) std::swap(p, b);
  }
  float lp[16] = {}, lc[12] = {};
  for (int i = 0; i < 4; i++) {
    if (!best[i].l) continue;
    const PointLight& l = *best[i].l;
    float p[4] = {l.pos.x, l.pos.y, l.pos.z, l.radius}, c[3] = {l.color.x, l.color.y, l.color.z};
    std::copy(p, p + 4, lp + i * 4);
    std::copy(c, c + 3, lc + i * 3);
  }
  SetShaderValueV(sh_, loc_.lpos, lp, SHADER_UNIFORM_VEC4, 4);
  SetShaderValueV(sh_, loc_.lcol, lc, SHADER_UNIFORM_VEC3, 4);
}

void Renderer::setBlend(Blend b) {
  rlDrawRenderBatchActive();
  switch (b) {
    case Blend::Opaque: rlSetBlendMode(RL_BLEND_ALPHA); break;
    case Blend::Alpha: rlSetBlendMode(RL_BLEND_ALPHA); break;
    case Blend::Additive: rlSetBlendMode(RL_BLEND_ADDITIVE); break;
    case Blend::Subtract:
      rlSetBlendFactors(RL_ZERO, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD);
      rlSetBlendMode(RL_BLEND_CUSTOM);
      break;
  }
}

void Renderer::draw(const Mesh& mesh, Texture2D tex, const Matrix& xform, const DrawParams& p) {
  if (mesh.vertexCount == 0) return;
  int shade = (int)p.shade, cut = (int)p.cut;
  float tint[4] = {p.tint.r / 255.0f, p.tint.g / 255.0f, p.tint.b / 255.0f, p.tint.a / 255.0f};
  SetShaderValue(sh_, loc_.shade, &shade, SHADER_UNIFORM_INT);
  SetShaderValue(sh_, loc_.cut, &cut, SHADER_UNIFORM_INT);
  SetShaderValue(sh_, loc_.uvo, &p.uvOffset, SHADER_UNIFORM_VEC2);
  SetShaderValue(sh_, loc_.tint, tint, SHADER_UNIFORM_VEC4);
  mat_.maps[MATERIAL_MAP_DIFFUSE].texture = tex.id ? tex : white_;
  if (p.blend != Blend::Opaque) {
    setBlend(p.blend);
    rlDisableDepthMask();
  }
  if (p.doubleSided) rlDisableBackfaceCulling();
  DrawMesh(mesh, mat_, xform);
  if (p.doubleSided) rlEnableBackfaceCulling();
  if (p.blend != Blend::Opaque) {
    rlEnableDepthMask();
    setBlend(Blend::Alpha);
  }
}

void Renderer::sprite(Texture2D tex, Vector3 pos, Vector2 size, Color color, Blend blend, Rectangle src) {
  Vector3 f = Vector3Normalize(cam_.target - cam_.position);
  Vector3 r = Vector3Normalize(Vector3CrossProduct(f, cam_.up));
  Vector3 u = Vector3CrossProduct(r, f);
  r = r * (size.x * 0.5f);
  u = u * (size.y * 0.5f);
  Queued q;
  q.tex = tex.id ? tex : white_;
  q.p[0] = pos - r - u;
  q.p[1] = pos + r - u;
  q.p[2] = pos + r + u;
  q.p[3] = pos - r + u;
  q.uv[0] = {src.x, src.y + src.height};
  q.uv[1] = {src.x + src.width, src.y + src.height};
  q.uv[2] = {src.x + src.width, src.y};
  q.uv[3] = {src.x, src.y};
  for (Color& c : q.c) c = color;
  q.blend = blend;
  q.depth = Vector3DistanceSqr(pos, cam_.position);
  queue_.push_back(q);
}

void Renderer::quad(Texture2D tex, const Vector3 p[4], const Color c[4], Blend blend) {
  Queued q;
  q.tex = tex.id ? tex : white_;
  const Vector2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
  for (int i = 0; i < 4; i++) {
    q.p[i] = p[i];
    q.c[i] = c[i];
    q.uv[i] = uv[i];
  }
  q.blend = blend;
  q.depth = Vector3DistanceSqr((p[0] + p[2]) * 0.5f, cam_.position);
  queue_.push_back(q);
}

void Renderer::line(Vector3 a, Vector3 b, float width, Color color, Blend blend) {
  Vector3 s = Vector3Normalize(Vector3CrossProduct(b - a, cam_.position - a)) * (width * 0.5f);
  Vector3 p[4] = {a - s, b - s, b + s, a + s};
  Color c[4] = {color, color, color, color};
  quad(white_, p, c, blend);
}

void Renderer::endScene() {
  std::stable_sort(queue_.begin(), queue_.end(), [](const Queued& a, const Queued& b) { return a.depth > b.depth; });
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  rlDisableBackfaceCulling();
  BeginShaderMode(fx_);
  Blend cur = Blend::Alpha;
  setBlend(cur);
  for (const Queued& q : queue_) {
    if (q.blend != cur) {
      cur = q.blend;
      setBlend(cur);
    }
    rlSetTexture(q.tex.id);
    rlBegin(RL_QUADS);
    for (int i = 0; i < 4; i++) {
      rlColor4ub(q.c[i].r, q.c[i].g, q.c[i].b, q.c[i].a);
      rlTexCoord2f(q.uv[i].x, q.uv[i].y);
      rlVertex3f(q.p[i].x, q.p[i].y, q.p[i].z);
    }
    rlEnd();
  }
  rlSetTexture(0);
  setBlend(Blend::Alpha);
  EndShaderMode();
  rlEnableBackfaceCulling();
  rlEnableDepthMask();
  EndMode3D();
  EndTextureMode();
}

void Renderer::beginHud() {
  float psx = psx_ ? 1.0f : 0.0f;
  SetShaderValue(post_, postPsx_, &psx, SHADER_UNIFORM_FLOAT);
  BeginTextureMode(frame_);
  ClearBackground(BLACK);
  BeginShaderMode(post_);
  DrawTextureRec(scene_.texture, {0, 0, (float)W, -(float)H}, {0, 0}, WHITE);
  EndShaderMode();
}

void Renderer::endHud() { EndTextureMode(); }

Rectangle Renderer::viewport() const {
  float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
  float k = std::min(sw / W, sh / H);
  return {std::floor((sw - W * k) * 0.5f), std::floor((sh - H * k) * 0.5f), std::floor(W * k), std::floor(H * k)};
}

Vector2 Renderer::toInternal(Vector2 screen) const {
  Rectangle v = viewport();
  return {(screen.x - v.x) * W / v.width, (screen.y - v.y) * H / v.height};
}

void Renderer::present() {
  Rectangle dst = viewport();
  float crt = crt_ ? 1.0f : 0.0f;
  SetShaderValue(out_, outCrt_, &crt, SHADER_UNIFORM_FLOAT);
  SetTextureFilter(frame_.texture, crt_ ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
  ClearBackground(BLACK);
  BeginShaderMode(out_);
  DrawTexturePro(frame_.texture, {0, 0, (float)W, -(float)H}, dst, {0, 0}, 0, WHITE);
  EndShaderMode();
}

Vector2 Renderer::project(Vector3 w, bool* visible) const {
  Vector3 f = Vector3Normalize(cam_.target - cam_.position);
  if (visible) *visible = Vector3DotProduct(w - cam_.position, f) > 0.1f;
  return GetWorldToScreenEx(w, cam_, W, H);
}

Image Renderer::captureInternal() const {
  Image img = LoadImageFromTexture(frame_.texture);
  ImageFlipVertical(&img);
  ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
  return img;
}

}  // namespace eng
