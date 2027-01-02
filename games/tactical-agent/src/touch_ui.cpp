// Touch version of the controls: where the buttons sit, when they light up, and what a tap
// does in the menus.
#include <algorithm>

#include "game.hpp"
#include "script.hpp"

using namespace eng;

void Game::enableTouch(bool on) {
  touchOn_ = on;
  adaptScript(on);
  touch_.setActive(false);
}

// Called once per rendered frame, before the simulation steps.
void Game::poll(float dt) {
  if (touchOn_) {
    layoutTouch();
    touch_.update(input_, dt);
    // The controls leave when a gamepad is used, and come back at the first touch.
    if (touch_.touched()) padInUse_ = false;
    else if (input_.padActive()) padInUse_ = true;
  }
  input_.poll();
}

// The picture is 4:3, so a phone held sideways has a free band on each side for the thumbs.
// On a tablet there is none and the controls overlap the picture.
void Game::layoutTouch() {
  touch_.setActive(mode_ == Mode::Play && !padInUse_);
  const float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight(), pt = pointScale();
  const float u = pt * clampf(sh / pt / 390.0f, 0.8f, 1.35f);
  const Insets safe = safeArea();
  const Rectangle view = r_.viewport();
  touchNarrow_ = view.x < 110 * u;
  const float left = safe.left * 0.8f, right = sw - safe.right * 0.8f, bottom = sh - std::max(safe.bottom * 0.5f, 6 * u);

  touch_.placeStick({left + 78 * u, bottom - 78 * u}, 62 * u);
  touch_.placeButton(ActFire, {right - 48 * u, bottom - 52 * u}, 38 * u);
  touch_.placeButton(ActUse, {right - 126 * u, bottom - 40 * u}, 31 * u);
  touch_.placeButton(ActCrouch, {right - 112 * u, bottom - 112 * u}, 29 * u);
  touch_.placeButton(ActKnock, {right - 36 * u, bottom - 132 * u}, 29 * u);
  touch_.placeButton(ActView, {right - 78 * u, bottom - 182 * u}, 27 * u);
  touch_.placeButton(ActRation, {left + 36 * u, bottom - 184 * u}, 27 * u);
  touch_.placeButton(ActBox, {left + 100 * u, bottom - 176 * u}, 27 * u);
  touch_.placeButton(ActPause, touchNarrow_ ? Vector2{sw * 0.5f, 26 * u} : Vector2{right - 30 * u, 34 * u}, 19 * u);

  const bool vent = w_.inVent(p_.pos);
  const bool bomb = distXZ(p_.pos, w_.bomb) < 1.95f && p_.pos.y < 0.6f;
  touch_.look(ActUse, {bomb || p_.choke > 0 || chokeCandidate() >= 0, true});
  touch_.look(ActFire, {!p_.boxOn, p_.aim > 0});
  touch_.look(ActKnock, {!vent && !p_.boxOn && p_.stance != Stance::Prone, p_.wall});
  touch_.look(ActCrouch, {!vent && !p_.boxOn, p_.stance != Stance::Stand});
  touch_.look(ActView, {!vent, p_.firstPerson});
  touch_.look(ActRation, {p_.rations > 0 && p_.health < 100, p_.health < 50});
  touch_.look(ActBox, {p_.hasBox && !vent && p_.stance != Stance::Prone, p_.boxOn});
}

// Menu entries: shared by the drawing code and the taps. Fingers need taller rows.
Rectangle Game::menuRow(int i) const {
  const float gap = touchOn_ ? 23.0f : mode_ == Mode::Pause ? 14.0f : 15.0f;
  switch (mode_) {
    case Mode::Title: return {92, (touchOn_ ? 168.0f : 170.0f) + i * gap, 136, gap};
    case Mode::Pause: return {84, 76.0f + i * gap, 152, gap};
    default: return {104, 152.0f + i * gap, 112, gap};
  }
}

void Game::stepTouch() {
  Vector2 at;
  if (!touchOn_ || !touch_.takeTap(&at)) return;
  const Vector2 p = r_.toInternal(at);
  auto rows = [&](int count) {
    for (int i = 0; i < count; i++) {
      Rectangle r = menuRow(i);
      if (CheckCollisionPointRec(p, {r.x - 20, r.y - 8, r.width + 40, r.height})) {
        menu_ = i;
        input_.inject(ActOk);
      }
    }
  };
  switch (mode_) {
    case Mode::Title:
    case Mode::GameOver: rows(2); break;
    case Mode::Pause: rows(4); break;
    case Mode::Briefing:  // bottom right corner: skip
    case Mode::Win: input_.inject(p.x > 228 && p.y > 200 && !lastPage() ? ActPause : ActOk); break;
    case Mode::Stats: input_.inject(p.x > 160 ? ActRestart : ActOk); break;
    case Mode::Intro: input_.inject(ActOk); break;
    default: break;
  }
}

void Game::drawTouch() {
  if (!touchOn_) return;
  const float pt = pointScale();
  touch_.draw(pt * clampf(GetScreenHeight() / pt / 390.0f, 0.8f, 1.35f) * 1.3f);
}

void Game::suspend() {
  if (mode_ == Mode::Play) setMode(Mode::Pause);
}
