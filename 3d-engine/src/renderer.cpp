#include "engine/engine.hpp"

#include "raymath.h"

namespace eng {

static const char* SCENE_VS = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform float snap;
uniform vec2 snapRes;
uniform vec3 lightDir;
uniform vec3 ambient;
uniform float unlit;

noperspective out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragWorldPos;

void main() {
    vec4 world = matModel * vec4(vertexPosition, 1.0);
    fragWorldPos = world.xyz;
    vec3 n = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    float ndl = max(dot(n, normalize(lightDir)), 0.0);
    float wrap = 0.30 + 0.70 * ndl;
    vec3 lit = (unlit > 0.5) ? vec3(1.0) : (ambient + vec3(wrap));
    fragColor = vec4(vertexColor.rgb * lit, vertexColor.a);
    fragTexCoord = vertexTexCoord;
    vec4 clip = mvp * vec4(vertexPosition, 1.0);
    if (snap > 0.5 && clip.w > 0.0) {
        vec2 ndc = clip.xy / clip.w;
        ndc = floor(ndc * snapRes + 0.5) / snapRes;
        clip.xy = ndc * clip.w;
    }
    gl_Position = clip;
}
)";

static const char* SCENE_FS = R"(
#version 330
noperspective in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragWorldPos;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float fogNear;
uniform float fogFar;
uniform vec3 fogColor;
uniform vec3 camPos;
uniform float ditherAmt;

out vec4 finalColor;

float bayer(vec2 p) {
    int x = int(mod(p.x, 4.0));
    int y = int(mod(p.y, 4.0));
    int i = x + y * 4;
    int m[16];
    m[0]=0; m[1]=8; m[2]=2; m[3]=10;
    m[4]=12; m[5]=4; m[6]=14; m[7]=6;
    m[8]=3; m[9]=11; m[10]=1; m[11]=9;
    m[12]=15; m[13]=7; m[14]=13; m[15]=5;
    return float(m[i]) / 16.0;
}

void main() {
    vec4 texel = texture(texture0, fragTexCoord);
    vec3 col = texel.rgb * fragColor.rgb * colDiffuse.rgb;
    float dist = length(fragWorldPos - camPos);
    float fog = clamp((dist - fogNear) / max(0.001, fogFar - fogNear), 0.0, 1.0);
    col = mix(col, fogColor, fog * 0.88);
    if (ditherAmt > 0.5) {
        col += (bayer(gl_FragCoord.xy) - 0.5) / 32.0;
    }
    col = floor(col * 31.0 + 0.5) / 31.0;
    finalColor = vec4(col, 1.0);
}
)";

static const char* BLIT_VS = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec2 fragTexCoord;
void main() {
    fragTexCoord = vertexTexCoord;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

static const char* BLIT_FS = R"(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float crt;
out vec4 finalColor;
void main() {
    vec3 col = texture(texture0, fragTexCoord).rgb * colDiffuse.rgb;
    if (crt > 0.5) {
        float scan = 0.82 + 0.18 * sin(fragTexCoord.y * 240.0 * 3.14159);
        col *= scan;
        float vig = smoothstep(0.95, 0.35, length(fragTexCoord - vec2(0.5)));
        col *= mix(0.72, 1.0, vig);
        col.r *= 1.04;
        col.b *= 0.96;
    }
    finalColor = vec4(col, 1.0);
}
)";

void Renderer::init(const RenderSettings& settings) {
  settings_ = settings;
  target_ = LoadRenderTexture(settings_.internalW, settings_.internalH);
  SetTextureFilter(target_.texture, TEXTURE_FILTER_POINT);
  scene_ = LoadShaderFromMemory(SCENE_VS, SCENE_FS);
  blit_ = LoadShaderFromMemory(BLIT_VS, BLIT_FS);
  locSnap_ = GetShaderLocation(scene_, "snap");
  locSnapRes_ = GetShaderLocation(scene_, "snapRes");
  locLight_ = GetShaderLocation(scene_, "lightDir");
  locAmbient_ = GetShaderLocation(scene_, "ambient");
  locFogNear_ = GetShaderLocation(scene_, "fogNear");
  locFogFar_ = GetShaderLocation(scene_, "fogFar");
  locFogColor_ = GetShaderLocation(scene_, "fogColor");
  locCam_ = GetShaderLocation(scene_, "camPos");
  locDither_ = GetShaderLocation(scene_, "ditherAmt");
  locUnlit_ = GetShaderLocation(scene_, "unlit");
  locCrt_ = GetShaderLocation(blit_, "crt");
  white_ = makeWhiteTex();
  material_ = LoadMaterialDefault();
  material_.shader = scene_;
  ready_ = true;
}

void Renderer::shutdown() {
  if (!ready_) return;
  UnloadRenderTexture(target_);
  UnloadShader(scene_);
  UnloadShader(blit_);
  UnloadTexture(white_);
  material_.shader = Shader{};
  UnloadMaterial(material_);
  ready_ = false;
}

void Renderer::beginScene(const Camera3D& cam) {
  BeginTextureMode(target_);
  ClearBackground(settings_.clear);
  BeginMode3D(cam);

  float snap = settings_.psx ? 1.0f : 0.0f;
  float snapRes[2] = {settings_.internalW * 0.5f, settings_.internalH * 0.5f};
  float light[3] = {settings_.lightDir.x, settings_.lightDir.y, settings_.lightDir.z};
  float amb[3] = {settings_.ambient.x, settings_.ambient.y, settings_.ambient.z};
  float fogC[3] = {settings_.fogColor.x, settings_.fogColor.y, settings_.fogColor.z};
  float camP[3] = {cam.position.x, cam.position.y, cam.position.z};
  float dither = settings_.psx ? 1.0f : 0.0f;
  float unlit = 0.0f;
  SetShaderValue(scene_, locSnap_, &snap, SHADER_UNIFORM_FLOAT);
  SetShaderValue(scene_, locSnapRes_, snapRes, SHADER_UNIFORM_VEC2);
  SetShaderValue(scene_, locLight_, light, SHADER_UNIFORM_VEC3);
  SetShaderValue(scene_, locAmbient_, amb, SHADER_UNIFORM_VEC3);
  SetShaderValue(scene_, locFogNear_, &settings_.fogNear, SHADER_UNIFORM_FLOAT);
  SetShaderValue(scene_, locFogFar_, &settings_.fogFar, SHADER_UNIFORM_FLOAT);
  SetShaderValue(scene_, locFogColor_, fogC, SHADER_UNIFORM_VEC3);
  SetShaderValue(scene_, locCam_, camP, SHADER_UNIFORM_VEC3);
  SetShaderValue(scene_, locDither_, &dither, SHADER_UNIFORM_FLOAT);
  SetShaderValue(scene_, locUnlit_, &unlit, SHADER_UNIFORM_FLOAT);
}

void Renderer::drawMeshXform(Mesh mesh, Texture2D tex, Matrix xform, Color tint, bool unlit) {
  float u = unlit ? 1.0f : 0.0f;
  SetShaderValue(scene_, locUnlit_, &u, SHADER_UNIFORM_FLOAT);
  material_.maps[MATERIAL_MAP_DIFFUSE].texture = tex.id ? tex : white_;
  material_.maps[MATERIAL_MAP_DIFFUSE].color = tint;
  DrawMesh(mesh, material_, xform);
}

void Renderer::drawEntity(const Entity& e) {
  if (!e.visible || !e.hasMesh) return;
  Matrix t = MatrixTranslate(e.position.x, e.position.y, e.position.z);
  Matrix r = MatrixRotateXYZ(Vector3{e.pitch, e.yaw, e.roll});
  Matrix s = MatrixScale(e.scale.x, e.scale.y, e.scale.z);
  Matrix x = MatrixMultiply(MatrixMultiply(s, r), t);
  drawMeshXform(e.mesh, e.texture, x, e.tint, e.unlit);
}

void Renderer::endScene() {
  EndMode3D();
  EndTextureMode();
}

void Renderer::present() {
  int sw = GetScreenWidth();
  int sh = GetScreenHeight();
  ClearBackground(BLACK);
  float scale = std::min((float)sw / settings_.internalW, (float)sh / settings_.internalH);
  // Integer scale when possible for crunchy pixels.
  if (scale >= 1.0f) scale = std::floor(scale);
  float dw = settings_.internalW * scale;
  float dh = settings_.internalH * scale;
  float dx = (sw - dw) * 0.5f;
  float dy = (sh - dh) * 0.5f;
  float crt = settings_.crt ? 1.0f : 0.0f;
  SetShaderValue(blit_, locCrt_, &crt, SHADER_UNIFORM_FLOAT);
  BeginShaderMode(blit_);
  Rectangle src{0, 0, (float)target_.texture.width, -(float)target_.texture.height};
  Rectangle dst{dx, dy, dw, dh};
  DrawTexturePro(target_.texture, src, dst, Vector2{0, 0}, 0, WHITE);
  EndShaderMode();
}

Image Renderer::capturePresented() { return LoadImageFromScreen(); }

}  // namespace eng
