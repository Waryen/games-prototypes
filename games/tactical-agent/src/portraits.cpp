#include "portraits.hpp"

#include <algorithm>
#include <future>
#include <vector>

using namespace eng;

namespace {

enum Mat { MSkin, MHair, MEye, MCloth, MBand, MLip, MMouth, MMetal };

struct Hit {
  float d;
  Mat m;
};

float ell(Vector3 p, Vector3 c, Vector3 r) {
  Vector3 q = p - c;
  Vector3 a{q.x / r.x, q.y / r.y, q.z / r.z}, b{a.x / r.x, a.y / r.y, a.z / r.z};
  float k0 = Vector3Length(a), k1 = Vector3Length(b);
  return k1 < 1e-5f ? -std::min({r.x, r.y, r.z}) : k0 * (k0 - 1) / k1;
}
float cap(Vector3 p, Vector3 a, Vector3 b, float ra, float rb) {
  Vector3 pa = p - a, ba = b - a;
  float h = saturate(Vector3DotProduct(pa, ba) / Vector3DotProduct(ba, ba));
  return Vector3Length(pa - ba * h) - mixf(ra, rb, h);
}
float smin(float a, float b, float k) {
  float h = std::max(k - std::fabs(a - b), 0.0f) / k;
  return std::min(a, b) - h * h * k * 0.25f;
}
float smax(float a, float b, float k) { return -smin(-a, -b, k); }

struct Params {
  Face face;
  float mouth = 0;
  bool blink = false;
};

Hit scene(Vector3 p, const Params& k) {
  const bool com = k.face == Face::Commander, op = k.face == Face::Operator, ag = k.face == Face::Agent;
  Vector3 s{std::fabs(p.x), p.y, p.z};
  float jawW = op ? 0.47f : com ? 0.60f : 0.57f;

  float d = ell(p, {0, 0.25f, -0.08f}, {0.74f, 0.86f, 0.88f});
  float drop = k.mouth * 0.06f;
  d = smin(d, ell(p, {0, -0.40f - drop, 0.13f}, {jawW, 0.52f, 0.60f}), 0.30f);
  d = smin(d, ell(p, {0, -0.78f - drop, 0.52f}, {op ? 0.13f : 0.20f, 0.14f, 0.17f}), 0.20f);           // chin
  d = smin(d, ell(s, {0.43f, -0.06f, 0.50f}, {0.17f, 0.12f, 0.20f}), 0.16f);                            // cheekbones
  d = smin(d, cap(s, {0.10f, 0.20f, 0.79f}, {0.46f, 0.22f, 0.60f}, op ? 0.035f : 0.075f, 0.05f), 0.10f);  // brow
  d = smax(d, -ell(s, {0.29f, 0.04f, 0.90f}, {0.17f, 0.12f, 0.19f}), 0.10f);                            // sockets
  float nose = cap(p, {0, 0.14f, 0.78f}, {0, -0.17f, op ? 0.95f : 1.02f}, 0.05f, op ? 0.065f : 0.085f);
  nose = smin(nose, ell(s, {0.085f, -0.20f, 0.88f}, {0.055f, 0.05f, 0.08f}), 0.06f);
  d = smin(d, nose, 0.07f);
  d = smin(d, ell(s, {0.75f, 0.0f, -0.02f}, {0.07f, 0.19f, 0.13f}), 0.04f);                              // ears
  if (!op) d = smax(d, -cap(s, {0.15f, -0.20f, 0.92f}, {0.31f, -0.46f, 0.74f}, 0.018f, 0.018f), 0.05f);  // nasolabial folds
  d = smin(d, cap(p, {0, -0.55f, -0.12f}, {0, -1.7f, -0.25f}, op ? 0.30f : 0.42f, op ? 0.32f : 0.48f), 0.10f);
  Hit h{d, MSkin};
  auto put = [&](float v, Mat m) {
    if (v < h.d) h = {v, m};
  };

  // mouth
  float my = -0.46f;
  float open = ell(p, {0, my - drop * 0.9f, 0.78f}, {0.17f, 0.012f + k.mouth * 0.055f, 0.16f});
  h.d = smax(h.d, -open, 0.02f);
  if (open < 0.015f && h.d > -0.02f && h.d < 0.03f) h.m = MMouth;
  put(ell(p, {0, my + 0.035f + k.mouth * 0.01f, 0.755f}, {0.18f, 0.032f, 0.075f}), MLip);
  put(ell(p, {0, my - 0.045f - drop * 1.8f, 0.735f}, {0.15f, 0.042f, 0.085f}), MLip);

  // eyes and lids
  put(ell(s, {0.285f, 0.045f, 0.655f}, {0.125f, 0.095f, 0.115f}), MEye);
  float lidY = k.blink ? -0.01f : 0.075f;
  float lid = ell(s, {0.285f, 0.05f, 0.65f}, {0.145f, 0.112f, 0.132f});
  lid = std::max(lid, lidY - p.y + (s.x - 0.285f) * 0.12f);
  put(lid, MSkin);

  // hair and headgear
  float n = 0.035f * std::sin(p.x * 17 + p.y * 5) * std::sin(p.y * 13 + p.z * 9) + 0.02f * std::sin(p.x * 41 + p.z * 23);
  if (ag) {
    float hair = ell(p, {0, 0.34f, -0.16f}, {0.83f, 0.90f, 0.93f}) + n;
    float line = 0.55f + 0.06f * std::sin(p.x * 11) - 0.95f * std::max(0.0f, s.x - 0.50f);
    hair = smax(hair, (line - p.y) * (p.z > 0.05f ? 1.0f : 0.25f) - (p.z > 0.05f ? 0.0f : 0.25f), 0.05f);
    put(hair, MHair);
    for (int i = -2; i <= 2; i++) put(cap(p, {i * 0.16f, 0.92f, 0.66f}, {i * 0.21f + 0.05f, 0.44f - 0.05f * (i & 1), 0.89f}, 0.075f, 0.015f), MHair);
    float band = std::fabs(ell(p, {0, 0.25f, -0.08f}, {0.775f, 0.895f, 0.915f})) - 0.03f;
    put(std::max(band, std::fabs(p.y - 0.47f - p.z * 0.05f) - 0.095f), MBand);
    put(cap(p, {0.35f, 0.45f, -0.95f}, {1.15f, -0.25f, -0.9f}, 0.09f, 0.05f), MBand);
  } else if (com) {
    float hair = ell(p, {0, 0.25f, -0.12f}, {0.785f, 0.86f, 0.90f}) + n * 0.25f;
    hair = smax(hair, std::max(p.z - 0.18f, 0.02f - p.y), 0.05f);
    put(hair, MHair);
    float beret = ell(p, {0.10f, 0.82f, -0.08f}, {0.98f, 0.36f, 0.98f});
    beret = smin(beret, ell(p, {0.55f, 0.66f, 0.1f}, {0.52f, 0.28f, 0.66f}), 0.2f);
    put(smax(beret, 0.53f - p.y, 0.04f), MBand);
    put(ell(p, {-0.26f, 0.72f, 0.80f}, {0.11f, 0.12f, 0.07f}), MMetal);
    float mo = cap(s, {0.03f, -0.325f, 0.86f}, {0.25f, -0.41f, 0.72f}, 0.062f, 0.035f) + n * 0.4f;
    put(mo, MHair);
    put(cap(s, {0.16f, 0.235f, 0.845f}, {0.44f, 0.24f, 0.69f}, 0.045f, 0.03f) + n * 0.2f, MHair);
  } else {
    float hair = ell(p, {0, 0.32f, -0.14f}, {0.86f, 0.90f, 0.94f}) + n * 0.5f;
    float part = 0.62f - 1.2f * std::max(0.0f, std::fabs(p.x + 0.18f) - 0.15f);
    hair = smax(hair, p.z > 0.1f ? part - p.y : -1.0f, 0.06f);
    hair = smin(hair, ell(p, {0, -0.25f, -0.42f}, {0.84f, 0.95f, 0.48f}) + n * 0.5f, 0.15f);
    hair = smin(hair, cap(s, {0.72f, 0.3f, 0.28f}, {0.70f, -0.75f, 0.12f}, 0.17f, 0.10f) + n * 0.4f, 0.1f);
    put(hair, MHair);
    put(cap(s, {0.14f, 0.235f, 0.825f}, {0.43f, 0.25f, 0.68f}, 0.02f, 0.014f), MHair);
    put(ell(s, {0.90f, 0.02f, 0.05f}, {0.10f, 0.20f, 0.20f}), MMetal);                         // headset
    put(cap(p, {-0.88f, -0.08f, 0.15f}, {-0.34f, -0.60f, 0.92f}, 0.025f, 0.025f), MMetal);
    put(ell(p, {-0.30f, -0.62f, 0.93f}, {0.07f, 0.05f, 0.05f}), MMetal);
  }
  if (ag) put(cap(s, {0.17f, 0.215f, 0.845f}, {0.45f, 0.24f, 0.68f}, 0.032f, 0.02f) + n * 0.15f, MHair);

  // clothes
  float body = ell(p, {0, -2.12f, -0.30f}, {op ? 1.25f : 1.75f, 0.86f, 0.66f});
  body = smin(body, cap(p, {0, -1.25f, -0.20f}, {0, -1.6f, -0.25f}, op ? 0.44f : 0.58f, 0.75f), 0.15f);
  put(body, MCloth);
  if (!op) put(cap(s, {0.52f, -1.35f, 0.33f}, {0.72f, -2.4f, 0.45f}, 0.12f, 0.12f), MMetal);
  return h;
}

// 0..1 luminance, or -1 for background.
void renderFace(const Params& k, std::vector<float>& lum, std::vector<float>& depth) {
  const int SS = 2, W = Portraits::W * SS, H = Portraits::H * SS;
  lum.assign(W * H, 0);
  depth.assign(W * H, 99);
  float yaw = k.face == Face::Agent ? -0.42f : 0.40f;
  Vector3 fwd = yawDir(yaw);
  Vector3 cam = fwd * 5.2f + Vector3{0, -0.05f, 0}, target{0, -0.26f, 0};
  Vector3 f = Vector3Normalize(target - cam), r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0})), u = Vector3CrossProduct(r, f);
  Vector3 L = Vector3Normalize(r * (k.face == Face::Agent ? 0.75f : -0.75f) + Vector3{0, 0.85f, 0} - f * 0.55f);
  Vector3 rim = Vector3Normalize(r * (k.face == Face::Agent ? -1.0f : 1.0f) + Vector3{0, 0.2f, 0} + f * 0.5f);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float sx = (x + 0.5f - W * 0.5f) / (H * 0.5f), sy = -(y + 0.5f - H * 0.5f) / (H * 0.5f);
      Vector3 d = Vector3Normalize(f + (r * sx + u * sy) * 0.30f);
      float t = 3.4f;
      Hit h{1, MSkin};
      for (int i = 0; i < 64 && t < 8; i++) {
        h = scene(cam + d * t, k);
        if (h.d < 0.003f) break;
        t += h.d * 0.85f;
      }
      if (h.d > 0.02f) {
        lum[y * W + x] = -1;
        continue;
      }
      Vector3 p = cam + d * t;
      const float e = 0.006f;
      Vector3 n = Vector3Normalize({scene(p + Vector3{e, 0, 0}, k).d - scene(p - Vector3{e, 0, 0}, k).d,
                                    scene(p + Vector3{0, e, 0}, k).d - scene(p - Vector3{0, e, 0}, k).d,
                                    scene(p + Vector3{0, 0, e}, k).d - scene(p - Vector3{0, 0, e}, k).d});
      float dif = std::max(0.0f, Vector3DotProduct(n, L)), ri = std::pow(std::max(0.0f, Vector3DotProduct(n, rim)), 3.0f);
      float sh = 1;
      for (float s = 0.06f; s < 1.2f;) {
        float q = scene(p + n * 0.02f + L * s, k).d;
        sh = std::min(sh, saturate(0.25f + 9 * q / s));
        if (q < 0.004f) {
          sh = 0;
          break;
        }
        s += std::max(0.03f, q);
      }
      float ao = saturate(scene(p + n * 0.14f, k).d / 0.14f);
      float v = (0.10f + 0.95f * dif * sh) * (0.45f + 0.55f * ao) + ri * 0.28f;
      switch (h.m) {
        case MSkin: v = v * 0.98f + 0.03f; break;
        case MHair: v = v * (k.face == Face::Commander ? 0.75f : 0.34f) * (0.75f + 0.5f * hash2(x / 2, y / 7, 3)) + ri * 0.15f; break;
        case MEye: {
          float side = p.x > 0 ? 1.0f : -1.0f;
          Vector3 c{side * 0.285f, 0.045f, 0.655f};
          Vector3 g = Vector3Normalize(p - c), look = Vector3Normalize(fwd * 0.55f + Vector3{0, 0, 0.9f});
          float a = Vector3DotProduct(g, look);
          v = a > 0.90f ? (a > 0.975f ? 0.02f : 0.22f) : 0.80f * (0.5f + 0.5f * ao);
          break;
        }
        case MCloth: v *= 0.42f; break;
        case MBand: v *= k.face == Face::Commander ? 0.48f : 0.62f; break;
        case MLip: v *= 0.72f; break;
        case MMouth: v = 0.02f; break;
        case MMetal: v = v * 0.55f + std::pow(dif, 12.0f) * 0.4f; break;
      }
      lum[y * W + x] = saturate(v);
      depth[y * W + x] = t;
    }
}

Canvas inkFace(const Params& k) {
  const int SS = 2, W = Portraits::W, H = Portraits::H;
  std::vector<float> lum, dep;
  renderFace(k, lum, dep);
  Canvas c(W, H);
  auto L = [&](int x, int y) { return lum[std::clamp(y, 0, H * SS - 1) * W * SS + std::clamp(x, 0, W * SS - 1)]; };
  auto D = [&](int x, int y) { return dep[std::clamp(y, 0, H * SS - 1) * W * SS + std::clamp(x, 0, W * SS - 1)]; };
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float v = 0;
      int bg = 0;
      for (int j = 0; j < SS; j++)
        for (int i = 0; i < SS; i++) {
          float q = L(x * SS + i, y * SS + j);
          if (q < 0) bg++;
          else v += q;
        }
      if (bg >= 2) {
        // soft backlight behind the head
        float dx = (x - W * 0.5f) / (W * 0.5f), dy = (y - H * 0.42f) / (H * 0.5f);
        v = 0.17f * saturate(1.1f - std::sqrt(dx * dx + dy * dy)) + 0.03f;
      } else {
        v /= (SS * SS - bg);
        v = std::pow(v, 0.82f);
        v = v * v * (3 - 2 * v) * 0.55f + v * 0.45f;  // contrast
        float e = std::fabs(D(x * SS + 2, y * SS) - D(x * SS - 2, y * SS)) + std::fabs(D(x * SS, y * SS + 2) - D(x * SS, y * SS - 2));
        if (e > 0.45f) v *= 0.25f;  // ink outline
      }
      // 10 levels with a light ordered dither
      float dither = (((x + y * 2) & 3) - 1.5f) / 4.0f;
      float q = clampf(std::round(v * 10 + dither * 0.7f) / 10.0f, 0, 1);
      c.at(x, y) = {(unsigned char)(6 + 196 * q * q), (unsigned char)(18 + 232 * q), (unsigned char)(16 + 190 * std::pow(q, 1.35f)), 255};
    }
  return c;
}

}  // namespace

void Portraits::build() {
  std::vector<std::future<Canvas>> jobs;
  for (int f = 0; f < (int)Face::Count; f++)
    for (int i = 0; i < 4; i++) {
      Params p{(Face)f, i < 3 ? i * 0.5f : 0.0f, i == 3};
      jobs.push_back(std::async(std::launch::async, inkFace, p));
    }
  Canvas sheet(W * 4, H * (int)Face::Count);
  for (size_t i = 0; i < jobs.size(); i++) sheet.blit(jobs[i].get(), (int)(i % 4) * W, (int)(i / 4) * H);
  sheet_ = sheet.upload(false);
}

void Portraits::unload() { UnloadTexture(sheet_); }

void Portraits::draw(Face f, float x, float y, int mouth, bool blink, Color tint) const {
  int col = blink && mouth == 0 ? 3 : mouth;
  DrawTextureRec(sheet_, {(float)col * W, (float)f * H, (float)W, (float)H}, {x, y}, tint);
}
