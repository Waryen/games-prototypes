// Everything drawn in 2D inside the 320x240 frame: HUD, radar, codec, menus.
#include <algorithm>
#include <cstdio>

#include "game.hpp"
#include "rlgl.h"
#include "script.hpp"

using namespace eng;

namespace {

constexpr Color kGreen{110, 224, 160, 255}, kDim{58, 130, 98, 255}, kDark{6, 22, 18, 255}, kRed{232, 54, 40, 255}, kAmber{240, 184, 60, 255},
    kWhite{232, 238, 232, 255}, kGrey{140, 152, 150, 255};

std::string fmt(const char* f, double a, double b = 0) {
  char t[64];
  std::snprintf(t, sizeof t, f, a, b);
  return t;
}
std::string clockText(float s) {
  int t = (int)std::ceil(s);
  char b[16];
  std::snprintf(b, sizeof b, "%02d:%02d", t / 60, t % 60);
  return b;
}
void panel(int x, int y, int w, int h, Color edge, unsigned char alpha = 190) {
  DrawRectangle(x, y, w, h, {4, 12, 12, alpha});
  DrawRectangle(x, y, w, 1, edge);
  DrawRectangle(x, y + h - 1, w, 1, edge);
  DrawRectangle(x, y, 1, h, edge);
  DrawRectangle(x + w - 1, y, 1, h, edge);
}
void scanlines(int x, int y, int w, int h, unsigned char a) {
  for (int j = y; j < y + h; j += 2) DrawRectangle(x, j, w, 1, {0, 0, 0, a});
}

}  // namespace

void Game::draw() {
  // Codec and statistics are full-screen 2D.
  const bool flat = mode_ == Mode::Briefing || mode_ == Mode::Win || mode_ == Mode::Stats;
  if (!flat) drawWorld();
  BeginDrawing();
  r_.beginHud();
  if (flat) ClearBackground(BLACK);
  switch (mode_) {
    case Mode::Title: drawTitle(); break;
    case Mode::Briefing:
    case Mode::Win: drawCodec(); break;
    case Mode::Intro: drawIntroText(); break;
    case Mode::Play: drawHud(); break;
    case Mode::Pause:
      drawHud();
      drawPause();
      break;
    case Mode::Dying:
    case Mode::GameOver: drawGameOver(); break;
    case Mode::Stats: drawStats(); break;
  }
  r_.endHud();
  r_.present();
  drawTouch();
  if (grab_) {
    rlDrawRenderBatchActive();
    *grab_ = LoadImageFromScreen();
  }
  EndDrawing();
}

Image Game::debugScreen() {
  Image img{};
  grab_ = &img;
  draw();
  grab_ = nullptr;
  return img;
}

// Application icon: the agent on a codec screen, 64x64 pixels enlarged without filtering.
bool Game::exportIcon(const std::string& file) const {
  const int n = 64;
  RenderTexture2D rt = LoadRenderTexture(n, n);
  BeginTextureMode(rt);
  ClearBackground({3, 18, 14, 255});
  for (int i = 0; i < n; i += 8) {
    DrawRectangle(i, 0, 1, n, {8, 40, 31, 255});
    DrawRectangle(0, i, n, 1, {8, 40, 31, 255});
  }
  faces_.draw(Face::Agent, (n - Portraits::W) / 2.0f, -5, 0, false, WHITE);
  scanlines(0, 0, n, n, 50);
  drawText("!", 54, 6, BLACK, 2);
  drawText("!", 53, 5, kRed, 2);
  EndTextureMode();
  Image img = LoadImageFromTexture(rt.texture);
  ImageFlipVertical(&img);
  ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
  ImageResizeNN(&img, 1024, 1024);
  bool ok = ExportImage(img, file.c_str());
  UnloadImage(img);
  UnloadRenderTexture(rt);
  return ok;
}

void Game::drawMarks() {
  for (const Guard& g : guards_) {
    if (g.markTime <= 0 || !g.active()) continue;
    float age = (g.mark == '!' ? 1.3f : 1.7f) - g.markTime;
    bool vis;
    Vector2 s = r_.project(g.pos + Vector3{0, 2.15f, 0}, &vis);
    if (!vis) continue;
    float pop = age < 0.09f ? 3.0f : 2.0f;
    std::string t(1, g.mark);
    Color c = g.mark == '!' ? (std::fmod(age, 0.16f) < 0.08f ? kRed : Color{255, 110, 80, 255}) : kAmber;
    if (s.x < -30 || s.x > 350 || s.y < -12 || s.y > 250) continue;
    s.x = clampf(s.x, 8, 312);  // stays readable at the edge of the picture
    float y = clampf(s.y - 7 * pop, 2, 200);
    drawText(t, s.x - pop + 1, y + 1, BLACK, (int)pop);
    drawText(t, s.x - pop, y, c, (int)pop);
  }
}

void Game::drawRadar(int x, int y, int size) {
  const bool jam = phase_ == Phase::Alert || phase_ == Phase::Evasion;
  Color edge = phase_ == Phase::Alert ? kRed : phase_ == Phase::Evasion ? kAmber : kDim;
  DrawRectangle(x, y, size, size, {3, 16, 13, 200});

  if (!jam) {
    const float S = World::kRadarScale;
    float left = std::floor(p_.pos.x * S - size / 2.0f), top = std::floor(p_.pos.z * S - size / 2.0f);
    BeginScissorMode(x, y, size, size);
    DrawTextureRec(w_.radar, {left, top, (float)size, (float)size}, {(float)x, (float)y}, WHITE);
    auto to = [&](Vector3 p) { return Vector2{x + p.x * S - left, y + p.z * S - top}; };
    rlDisableBackfaceCulling();
    auto cone = [&](Vector3 pos, float yaw, float range, float half, Color c) {
      Vector2 o = to(pos);
      const int n = 7;
      for (int i = 0; i < n; i++) {
        float a0 = yaw - half + 2 * half * i / n, a1 = yaw - half + 2 * half * (i + 1) / n;
        // Cones stop at walls: a real Soliton would not, but it reads better.
        auto reach = [&](float a) {
          Vector3 e = pos + Vector3{0, 1.6f, 0};
          RayHit h = w_.col.raycast(e, e + yawDir(a) * range, SolidSight);
          return range * (h.hit ? h.t : 1.0f);
        };
        Vector2 q0{o.x + std::sin(a0) * reach(a0) * S, o.y + std::cos(a0) * reach(a0) * S};
        Vector2 q1{o.x + std::sin(a1) * reach(a1) * S, o.y + std::cos(a1) * reach(a1) * S};
        DrawTriangle(o, q0, q1, c);
        DrawTriangle(o, q1, q0, {c.r, c.g, c.b, 0});
      }
    };
    for (const SecurityCam& c : cams_)
      if (c.alive) {
        cone(c.spawn.pos, c.yaw, 8.5f, 0.38f, {220, 150, 60, 90});
        Vector2 o = to(c.spawn.pos);
        DrawRectangle((int)o.x - 1, (int)o.y - 1, 2, 2, kAmber);
      }
    for (const Guard& g : guards_) {
      if (!g.active()) continue;
      bool same = std::fabs(g.pos.y - p_.pos.y) < 1.6f;
      Vector2 o = to(g.pos);
      if (o.x < x - 32 || o.x > x + size + 32 || o.y < y - 32 || o.y > y + size + 32) continue;
      Color c = g.state == GuardState::Patrol || g.state == GuardState::Return ? Color{90, 196, 255, 165} : Color{255, 200, 70, 175};
      if (!same) c.a = 40;
      cone(g.pos, g.yaw + g.look, visionRange(), visionHalf(), c);
    }
    for (const Guard& g : guards_) {
      if (!g.active()) continue;
      Vector2 o = to(g.pos);
      bool same = std::fabs(g.pos.y - p_.pos.y) < 1.6f;
      DrawRectangle((int)o.x - 1, (int)o.y - 1, 3, 3, same ? Color{255, 70, 52, 255} : Color{150, 60, 50, 255});
    }
    for (const Item& i : items_)
      if (!i.taken && i.type == ItemType::Card) {
        Vector2 o = to(i.pos);
        if (std::fmod(time_, 0.8f) < 0.4f) DrawRectangle((int)o.x - 1, (int)o.y - 1, 2, 2, kWhite);
      }
    {
      Vector2 o = to(w_.bomb);
      if (std::fmod(time_, 0.6f) < 0.35f) DrawRectangle((int)o.x - 1, (int)o.y - 1, 3, 3, kAmber);
    }
    Vector2 me = to(p_.pos);
    {  // the agent: a small arrowhead
      auto pt = [&](float a, float r) { return Vector2{me.x + std::sin(p_.yaw + a) * r, me.y + std::cos(p_.yaw + a) * r}; };
      Vector2 a = pt(0, 4.5f), b = pt(2.5f, 3.6f), c = pt(-2.5f, 3.6f);
      DrawTriangle(a, b, c, kWhite);
      DrawTriangle(a, c, b, {255, 255, 255, 0});
      DrawRectangle((int)me.x - 1, (int)me.y - 1, 2, 2, kWhite);
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    EndScissorMode();
    // sweep line
    int sy = (int)std::fmod(time_ * 26, (float)size);
    DrawRectangle(x, y + sy, size, 1, {140, 255, 190, 40});
  } else {
    // Jammed: static and the countdown.
    Rectangle src{std::floor(hash2((int)(time_ * 30), 1, 5) * 64), std::floor(hash2((int)(time_ * 30), 2, 5) * 64), (float)size, (float)size};
    Color tint = phase_ == Phase::Alert ? Color{230, 70, 50, 150} : Color{220, 170, 60, 120};
    DrawTextureRec(a_.noise, src, {(float)x, (float)y}, tint);
    for (int i = 0; i < 3; i++) {
      int ly = (int)(hash2((int)(time_ * 14), i, 9) * (size - 4));
      DrawRectangle(x, y + ly, size, 2 + i, {tint.r, tint.g, tint.b, 120});
    }
    bool al = phase_ == Phase::Alert;
    DrawRectangle(x + 4, y + size / 2 - 17, size - 8, 34, {0, 0, 0, 200});
    bool on = !al || std::fmod(time_, 0.5f) < 0.36f;
    if (on) drawTextCentered(al ? "ALERTE" : "ÉVASION", x + size / 2.0f, y + size / 2.0f - 12, al ? kRed : kAmber);
    drawTextCentered(fmt("%05.2f", counter_), x + size / 2.0f, y + size / 2.0f + 1, kWhite, 1, 2);
  }
  scanlines(x, y, size, size, 46);
  DrawRectangle(x - 1, y - 1, size + 2, 1, edge);
  DrawRectangle(x - 1, y + size, size + 2, 1, edge);
  DrawRectangle(x - 1, y - 1, 1, size + 2, edge);
  DrawRectangle(x + size, y - 1, 1, size + 2, edge);
}

void Game::drawHud() {
  const Player& p = p_;
  const bool vent = w_.inVent(p.pos);

  if (pain_ > 0) DrawRectangle(0, 0, 320, 240, {150, 10, 6, (unsigned char)(90 * pain_)});
  drawMarks();

  // --- life gauge
  drawTextShadow("VIE", 10, 9, kWhite);
  const int bw = 92;
  DrawRectangle(9, 18, bw + 2, 7, {0, 0, 0, 210});
  DrawRectangle(10, 19, bw, 5, {52, 22, 18, 255});
  DrawRectangle(10, 19, (int)(bw * shownHealth_ / 100), 5, {220, 80, 50, 255});
  Color lc = p.health > 35 ? Color{96, 206, 150, 255} : Color{230, 150, 50, 255};
  int lw = (int)(bw * std::max(0.0f, p.health) / 100);
  DrawRectangle(10, 19, lw, 5, lc);
  DrawRectangle(10, 19, lw, 1, mixColor(lc, WHITE, 0.5f));
  DrawRectangle(10, 23, lw, 1, mulColor(lc, 0.6f));

  // --- mission clock
  Color tc = timeLeft_ < 60 ? (std::fmod(time_, 0.5f) < 0.25f ? kRed : kWhite) : kGrey;
  drawTextShadow(clockText(timeLeft_), 10, 30, tc);

  // --- radar
  drawRadar(244, 10, 66);
  if (phase_ == Phase::Caution) {
    drawTextCentered("PRUDENCE", 278, 80, kAmber);
    drawTextCentered(fmt("%05.2f", counter_), 278, 90, kAmber);
  }

  // --- weapon (bottom right) and item (bottom left)
  // With touch controls the corners are under the thumbs: both panels move to the middle.
  const int wx = touchOn_ ? 162 : 246, rx = touchOn_ ? 94 : 10;
  panel(wx, 206, 64, 24, kDim, 150);
  {
    Color m{176, 186, 184, 255}, d{74, 82, 84, 255};
    DrawRectangle(wx + 7, 211, 21, 4, m);
    DrawRectangle(wx + 7, 214, 21, 1, d);
    DrawRectangle(wx + 7, 215, 6, 8, d);
    DrawRectangle(wx + 14, 215, 4, 3, d);
    if (p.suppressor) DrawRectangle(wx + 28, 212, 9, 2, d);
    drawText(fmt("%.0f", p.ammo), wx + 60 - textWidth(fmt("%.0f", p.ammo)), 219, p.ammo > 3 ? kWhite : kRed);
    drawText(p.suppressor ? "P9 SD" : "P9", wx + 60 - textWidth(p.suppressor ? "P9 SD" : "P9"), 209, kGreen);
  }
  if (p.boxOn) {
    panel(rx, 206, 64, 24, kDim, 150);
    DrawRectangle(rx + 6, 210, 18, 15, {158, 124, 78, 255});
    DrawRectangle(rx + 6, 216, 18, 3, {196, 172, 124, 255});
    drawText("CARTON", rx + 28.0f, 214, kGreen);
  } else {
    panel(rx, 206, 64, 24, kDim, 150);
    DrawRectangle(rx + 6, 212, 18, 11, {156, 132, 70, 255});
    DrawRectangle(rx + 6, 212, 18, 2, {206, 184, 116, 255});
    DrawRectangle(rx + 10, 216, 10, 4, {90, 40, 30, 255});
    drawText("RATION", rx + 28.0f, 209, kGreen);
    drawText(fmt(touchOn_ ? "x%.0f" : "x%.0f  H", p.rations), rx + 28.0f, 219, p.rations ? kWhite : kGrey);
  }
  int ix = touchOn_ ? 230 : 78;
  if (p.card) {
    DrawRectangle(ix, 217, 15, 10, {196, 70, 52, 255});
    DrawRectangle(ix, 219, 15, 2, {40, 30, 30, 255});
    drawText("1", ix + 10, 220 - 1, kWhite);
    ix += 19;
  }
  if (p.hasBox && !p.boxOn) {
    DrawRectangle(ix, 216, 12, 11, {158, 124, 78, 255});
    DrawRectangle(ix, 220, 12, 2, {196, 172, 124, 255});
  }

  // --- disarm progress
  if (p.disarming || p.disarm > 0.01f) {
    panel(100, 42, 120, 22, kAmber);
    drawTextCentered("DÉSAMORÇAGE", 160, 46, kAmber);
    DrawRectangle(106, 56, 108, 4, {50, 34, 12, 255});
    DrawRectangle(106, 56, (int)(108 * p.disarm), 4, kGreen);
  }

  // --- first person frame
  if (p.firstPerson || vent) {
    if (!vent) {
      Color c{150, 230, 190, 190};
      DrawRectangle(156, 120, 3, 1, c);
      DrawRectangle(162, 120, 3, 1, c);
      DrawRectangle(160, 116, 1, 3, c);
      DrawRectangle(160, 122, 1, 3, c);
    }
    drawText(vent ? "CONDUIT" : "VUE SUBJECTIVE", 10, 42, {150, 230, 190, 160});
  }

  // --- area name
  if (roomTime_ < 3.2f && room_ >= 0 && p.disarm < 0.01f) {
    std::string n = w_.style(room_).label;
    std::string shown = utf8Prefix(n, (int)(roomTime_ * 26));
    float a = saturate((3.2f - roomTime_) * 2);
    drawText(shown, 161 - textWidth(n) / 2, 39, withAlpha(BLACK, a));
    drawText(shown, 160 - textWidth(n) / 2, 38, withAlpha(kWhite, a));
  }

  // --- messages and radio
  float ny = 184;
  if (radioTime_ > 0 && phase_ != Phase::Alert) {
    const int bx = touchOn_ && touchNarrow_ ? 74 : 44, bw = 320 - 2 * bx;
    std::vector<std::string> lines = wrapText(radioText_, bw - 12);
    int h = 13 + (int)lines.size() * kLineHeight;
    int y = 200 - h;
    DrawRectangle(bx, y, bw, h, {0, 8, 8, 170});
    DrawRectangle(bx, y, 2, h, kGreen);
    drawText(radioWho_, bx + 7.0f, y + 4, kGreen);
    for (size_t i = 0; i < lines.size(); i++) drawText(lines[i], bx + 7.0f, y + 14.0f + i * kLineHeight, kWhite);
    ny = y - 14.0f;
  }
  if (noticeTime_ > 0 && !p.disarming) {
    int w = textWidth(notice_);
    DrawRectangle(160 - w / 2 - 5, (int)ny - 3, w + 10, 14, {0, 0, 0, 160});
    drawTextCentered(notice_, 160, ny + 1, kWhite);
  }
}

void Game::drawTitle() {
  DrawRectangle(0, 0, 320, 240, {0, 8, 12, 110});
  DrawRectangleGradientV(0, 0, 320, 110, {0, 4, 8, 235}, {0, 4, 8, 60});
  DrawRectangleGradientV(0, 150, 320, 90, {0, 4, 8, 0}, {0, 4, 8, 235});
  // Logo: big letters sliced by thin lines.
  float in = smooth(0.0f, 1.2f, modeTime_);
  float x = 160 - (1 - in) * 60;
  Color c = withAlpha({214, 226, 222, 255}, in), g = withAlpha({36, 120, 100, 255}, in * 0.9f);
  drawTextCentered("TACTICAL", x + 2, 44, g, 5, 1);
  drawTextCentered("TACTICAL", x, 42, c, 5, 1);
  float x2 = 160 + (1 - in) * 60;
  drawTextCentered("AGENT", x2 + 2, 86, g, 5, 2);
  drawTextCentered("AGENT", x2, 84, c, 5, 2);
  for (int y = 40; y < 122; y += 3) DrawRectangle(20, y, 280, 1, {2, 10, 14, 120});
  DrawRectangle(40, 128, (int)(240 * in), 1, kRed);
  drawTextCentered("ESPIONNAGE ET INFILTRATION TACTIQUE", 160, 133, withAlpha(kGrey, in));

  const std::string items[] = {"NOUVELLE MISSION", touchOn_ ? std::string("EFFET CRT : ") + (r_.crt() ? "OUI" : "NON") : "QUITTER"};
  for (int i = 0; i < 2; i++) {
    bool sel = menu_ == i;
    float y = menuRow(i).y;
    if (sel) {
      float k = 0.6f + 0.4f * std::sin(time_ * 5);
      DrawRectangle(92, (int)y - 3, 136, 13, withAlpha({30, 110, 84, 255}, 0.55f * k));
      drawText("▶", 96, y, kGreen);
    }
    drawTextCentered(items[i], 160, y, sel ? kWhite : kGrey);
  }
  if (!touchOn_) drawTextCentered("ENTRÉE : VALIDER    F11 : PLEIN ÉCRAN    F2 : EFFET CRT", 160, 222, withAlpha(kDim, in));
}

void Game::drawCodec() {
  const std::vector<Line>& lines = mode_ == Mode::Win ? kDebrief : kBriefing;
  const Line& l = lines[page_];
  float open = smooth(0, 0.4f, modeTime_);
  DrawRectangle(0, 0, 320, 240, {1, 7, 6, 255});
  if (open < 1) {  // the screen unfolds from a bright line
    int h = (int)(110 * open);
    DrawRectangle(0, 120 - h, 320, std::max(1, h * 2), {20, 70, 54, 255});
    if (open < 0.9f) return;
  }
  // background grid
  for (int x = 0; x < 320; x += 16) DrawRectangle(x, 0, 1, 240, {4, 18, 15, 255});
  for (int y = 0; y < 240; y += 16) DrawRectangle(0, y, 320, 1, {4, 18, 15, 255});

  const bool agentTalks = l.who == Face::Agent;
  const bool typing = chars_ < utf8Length(l.text);
  Face caller = l.who;
  if (agentTalks)  // keep the last caller on the left screen
    for (size_t i = page_ + 1; i-- > 0;)
      if (lines[i].who != Face::Agent) {
        caller = lines[i].who;
        break;
      }
  if (caller == Face::Agent) caller = Face::Commander;

  const int py = 24, W = Portraits::W, H = Portraits::H;
  int mouth = typing ? (int)(hash2((int)(time_ * 11), 3, 4) * 2.99f) : 0;
  auto frame = [&](int x, Face f, bool talks) {
    DrawRectangle(x - 4, py - 4, W + 8, H + 8, {10, 40, 32, 255});
    DrawRectangle(x - 3, py - 3, W + 6, H + 6, talks ? kGreen : kDim);
    DrawRectangle(x - 2, py - 2, W + 4, H + 4, BLACK);
    bool blink = blink_ > 3.55f || (f == Face::Agent && blink_ > 1.8f && blink_ < 1.92f);
    float flick = 0.93f + 0.07f * hash2((int)(time_ * 24), x, 6);
    unsigned char v = (unsigned char)(255 * flick * (talks ? 1.0f : 0.62f));
    faces_.draw(f, (float)x, (float)py, talks ? mouth : 0, blink, {v, v, v, 255});
    scanlines(x, py, W, H, 60);
    int roll = (int)std::fmod(time_ * 34 + x, H + 24.0f) - 12;
    for (int j = 0; j < 8; j++)
      if (roll + j >= 0 && roll + j < H) DrawRectangle(x, py + roll + j, W, 1, {170, 255, 210, 16});
  };
  frame(24, caller, !agentTalks);
  frame(320 - 24 - W, Face::Agent, agentTalks);

  // centre: signal meter and frequency
  panel(98, 24, 124, 62, kDim, 255);
  drawText("PTT", 103, 29, kDim);
  for (int i = 0; i < 10; i++) {
    float lvl = typing ? 3 + 7 * hash2((int)(time_ * 16), 1, 8) : 2;
    bool on = 9 - i < lvl;
    int w = 24 + (9 - i) * 4;
    DrawRectangle(112 - 7, 38 + i * 4, w, 3, on ? (i < 2 ? kAmber : kGreen) : Color{12, 44, 34, 255});
  }
  drawText("141.52", 159, 50, {20, 70, 52, 255}, 2, 1);
  drawText("141.52", 158, 49, kGreen, 2, 1);
  drawText("MHz", 198, 68, kDim);
  panel(98, 92, 124, 16, kDim, 255);
  drawTextCentered(typing ? "TRANSMISSION" : "EN ATTENTE", 160, 97, typing && std::fmod(time_, 0.4f) < 0.2f ? kDim : kGreen);

  // --- text
  panel(16, 122, 288, 104, kDim, 235);
  drawText(faceName(l.who), 24, 128, kGreen);
  std::string shown = utf8Prefix(l.text, (int)chars_);
  if (l.key == "controls") {
    drawText(shown, 24, 140, kWhite);
    for (size_t i = 0; i < kControls.size(); i++) {
      int col = (int)(i % 2);
      float y = 153.0f + (i / 2) * 11.0f;
      float x = col ? 166.0f : 24.0f;
      drawText(kControls[i].first, x, y, kAmber);
      drawText(kControls[i].second, x + (col ? 54 : 46) + (i == 0 && !touchOn_ ? 24 : 0), y, kWhite);
    }
  } else {
    std::vector<std::string> wrapped = wrapText(l.text, 268);  // wrap the full text so words do not jump
    int left = (int)chars_;
    for (size_t i = 0; i < wrapped.size() && left > 0; i++) {
      drawText(utf8Prefix(wrapped[i], left), 24, 144.0f + i * 13, kWhite);
      left -= utf8Length(wrapped[i]) + 1;
    }
  }
  const bool last = lastPage();
  const std::string next = touchOn_ ? "TOUCHER" : "ENTRÉE";
  if (!typing && std::fmod(time_, 0.7f) < 0.45f) drawText("▼", 292, 217, kGreen);
  drawText(next + (last ? (mode_ == Mode::Win ? " : FIN" : " : DÉBUTER LA MISSION") : touchOn_ ? " : SUITE" : " : SUITE     TAB : PASSER"), 24, 229, kDim);
  if (touchOn_ && !last) {
    panel(240, 206, 60, 17, kDim, 255);
    drawTextCentered("PASSER", 270, 211, kGreen);
  }
  scanlines(0, 0, 320, 240, 26);
}

void Game::drawIntroText() {
  DrawRectangle(0, 0, 320, 28, BLACK);
  DrawRectangle(0, 212, 320, 28, BLACK);
  auto typed = [&](const char* s, float from, float x, float y, Color c) {
    if (modeTime_ > from) drawText(utf8Prefix(s, (int)((modeTime_ - from) * 24)), x, y, c);
  };
  float t = modeTime_;
  if (t < 3.6f) {
    typed("CHAMBRE DE LA CHARGE", 0.4f, 16, 217, kWhite);
    typed("DÉTONATION DANS 15 MINUTES", 1.3f, 16, 228, kRed);
  } else if (t < 7.2f) {
    typed("HALL D'ASSEMBLAGE", 4.0f, 16, 217, kWhite);
    typed("14 GARDES ARMÉS", 4.9f, 16, 228, kGrey);
  } else {
    typed("QUAI DE CHARGEMENT - 03:42", 7.6f, 16, 217, kWhite);
    typed("AGENT INFILTRÉ : CORBEAU", 8.6f, 16, 228, kGreen);
  }
  for (float edge : {0.0f, 3.6f, 7.2f}) {
    float d = t - edge;
    if (d >= 0 && d < 0.35f) DrawRectangle(0, 28, 320, 184, withAlpha(BLACK, 1 - d / 0.35f));
  }
  drawText(touchOn_ ? "TOUCHER : PASSER" : "ENTRÉE : PASSER", touchOn_ ? 234 : 244, 228, {70, 84, 80, 255});
}

void Game::drawPause() {
  DrawRectangle(0, 0, 320, 240, {0, 6, 8, 175});
  drawTextCentered("PAUSE", 160, 40, kWhite, 3, 2);
  DrawRectangle(100, 66, 120, 1, kDim);
  const std::string items[] = {"REPRENDRE", "RECOMMENCER LA MISSION", std::string("EFFET CRT : ") + (r_.crt() ? "OUI" : "NON"), "ÉCRAN TITRE"};
  for (int i = 0; i < 4; i++) {
    float y = menuRow(i).y;
    if (menu_ == i) {
      DrawRectangle(84, (int)y - 3, 152, 13, {30, 110, 84, 130});
      drawText("▶", 88, y, kGreen);
    }
    drawTextCentered(items[i], 160, y, menu_ == i ? kWhite : kGrey);
  }
  if (touchOn_) {
    panel(22, 176, 276, 40, kDim, 215);
    for (size_t i = 0; i < kTouchTips.size(); i++) drawText(kTouchTips[i], 30, 182.0f + i * 11, kWhite);
  } else {
    panel(22, 140, 282, 76, kDim, 215);
    for (size_t i = 0; i < kControls.size(); i++) {
      int col = (int)(i % 2);
      float y = 146.0f + (i / 2) * 11.0f, x = col ? 166.0f : 32.0f;
      drawText(kControls[i].first, x, y, kAmber);
      drawText(kControls[i].second, x + (col ? 54 : 46) + (i == 0 ? 24 : 0), y, kWhite);
    }
  }
  drawTextCentered("OBJECTIF : DÉSAMORCER LA CHARGE, CHAMBRE NORD", 160, 225, kGreen);
}

void Game::drawGameOver() {
  float k = mode_ == Mode::Dying ? saturate((modeTime_ - 0.6f) / 2.4f) : 1.0f;
  DrawRectangle(0, 0, 320, 240, {(unsigned char)(70 * (1 - k)), 0, 0, (unsigned char)(70 + 165 * k)});
  if (mode_ == Mode::Dying) {
    if (modeTime_ > 1.0f) drawTextCentered("« Corbeau ? Réponds ! Corbeau ! »", 160, 196, withAlpha(kWhite, saturate(modeTime_ - 1.0f)));
    return;
  }
  int spread = (int)(1 + 3 * (1 - smooth(0, 0.8f, modeTime_)));
  drawTextCentered("MISSION", 160, 44, {180, 24, 18, 255}, 4, spread);
  drawTextCentered("ÉCHOUÉE", 160, 90, {180, 24, 18, 255}, 4, spread);
  for (int y = 40; y < 122; y += 3) DrawRectangle(20, y, 280, 1, {0, 0, 0, 120});
  drawTextCentered(cause_, 160, 124, kGrey);
  const char* items[] = {"CONTINUER", "ABANDONNER"};
  for (int i = 0; i < 2; i++) {
    float y = menuRow(i).y;
    if (menu_ == i) {
      DrawRectangle(104, (int)y - 3, 112, 13, {120, 24, 18, 150});
      drawText("▶", 108, y, kWhite);
    }
    drawTextCentered(items[i], 160, y, menu_ == i ? kWhite : kGrey);
  }
  if (!touchOn_) drawTextCentered("R : RECOMMENCER LA MISSION DEPUIS LE DÉBUT", 160, 222, {90, 60, 56, 255});
}

std::string Game::rank() const {
  const Stats& s = stats_;
  if (s.alerts == 0 && s.kills == 0 && s.continues == 0) return s.time < 300 ? "FANTÔME" : "CHOUETTE";
  if (s.kills >= 9) return "REQUIN";
  if (s.alerts >= 5 || s.continues >= 3) return "ÉLÉPHANT";
  if (s.alerts == 0) return "PANTHÈRE";
  if (s.time < 300) return "FAUCON";
  if (s.alerts <= 2) return "RENARD GRIS";
  return "CHACAL";
}

void Game::drawStats() {
  DrawRectangle(0, 0, 320, 240, {2, 8, 10, 255});
  for (int y = 0; y < 240; y += 8) DrawRectangle(0, y, 320, 1, {5, 18, 18, 255});
  drawTextCentered("MISSION ACCOMPLIE", 161, 23, {20, 80, 60, 255}, 2, 1);
  drawTextCentered("MISSION ACCOMPLIE", 160, 22, kWhite, 2, 1);
  DrawRectangle(40, 42, 240, 1, kGreen);
  const Stats& s = stats_;
  int t = (int)s.time;
  char tb[16];
  std::snprintf(tb, sizeof tb, "%02d:%02d", t / 60, t % 60);
  const std::pair<std::string, std::string> rows[] = {
      {"TEMPS DE JEU", tb},
      {"ALERTES", std::to_string(s.alerts)},
      {"ÉLIMINATIONS", std::to_string(s.kills)},
      {"TIRS / TOUCHÉS", std::to_string(s.shots) + " / " + std::to_string(s.hits)},
      {"DÉGÂTS SUBIS", std::to_string((int)s.damage)},
      {"RATIONS UTILISÉES", std::to_string(s.rations)},
      {"CONTINUES", std::to_string(s.continues)},
  };
  int i = 0;
  for (auto& [a, b] : rows) {
    if (modeTime_ < 0.3f + i * 0.18f) break;
    float y = 56.0f + i * 14;
    drawText(a, 62, y, kGrey);
    for (int x = 62 + textWidth(a) + 6; x < 252 - textWidth(b); x += 4) DrawRectangle(x, (int)y + 5, 1, 1, kDim);
    drawText(b, 258 - textWidth(b), y, kWhite);
    i++;
  }
  if (modeTime_ > 1.9f) {
    DrawRectangle(40, 160, 240, 1, kDim);
    drawTextCentered("NOM DE CODE ATTRIBUÉ", 160, 166, kGreen);
    drawTextCentered(rank(), 161, 190, {90, 60, 10, 255}, 3, 1);
    drawTextCentered(rank(), 160, 189, kAmber, 3, 1);
    if (std::fmod(time_, 1.0f) < 0.65f) drawTextCentered(touchOn_ ? "ÉCRAN TITRE               REJOUER" : "ENTRÉE : ÉCRAN TITRE     R : REJOUER", 160, 222, kGrey);
  }
  scanlines(0, 0, 320, 240, 30);
}
