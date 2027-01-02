#include "test_runner.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <vector>

#include "game.hpp"

using namespace eng;

namespace {

constexpr float kStep = 1.0f / 60.0f;

class Runner {
 public:
  Runner(Game& g, std::string out) : g_(g), out_(std::move(out)) {
    g_.input().setVirtual(true);
    g_.touch().setVirtual(true);
  }

  int run(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
      std::fprintf(stderr, "cannot open %s\n", path.c_str());
      return 2;
    }
    std::string line;
    int no = 0;
    while (std::getline(in, line) && !failed_) {
      no++;
      size_t h = line.find('#');
      if (h != std::string::npos) line.resize(h);
      std::istringstream ls(line);
      std::vector<std::string> a;
      for (std::string t; ls >> t;) a.push_back(t);
      if (a.empty()) continue;
      where_ = path + ":" + std::to_string(no) + ": " + line;
      exec(a);
    }
    save("final");
    if (failed_) screen("failure");
    if (!out_.empty()) std::ofstream(out_ + "/verdict.txt") << (failed_ ? "FAIL" : "PASS") << "\n";
    std::printf(failed_ ? "FAIL (%d checks)\n" : "PASS (%d checks)\n", checks_);
    return failed_ ? 1 : 0;
  }

 private:
  static float num(const std::vector<std::string>& a, size_t i, float def = 0) { return i < a.size() ? (float)std::atof(a[i].c_str()) : def; }

  // One simulated frame. Rendering every frame would be slow on a software GL: draw 1 out of 20.
  void tick() {
    g_.poll(kStep);
    g_.step(kStep);
    if (++frame_ % 20 == 0) g_.draw();
  }
  void ticks(int n) {
    while (n-- > 0) tick();
  }
  void key(const std::string& name, bool down) {
    int k = Input::keyFromName(name);
    if (!k) return fail("unknown key " + name);
    g_.input().setKey(k, down);
  }
  void fail(const std::string& why) {
    if (failed_) return;
    failed_ = true;
    std::fprintf(stderr, "%s\n  -> %s\n%s", where_.c_str(), why.c_str(), g_.stateJson().c_str());
  }

  std::string actual(const std::string& k) const {
    std::string t = g_.queryText(k);
    if (!t.empty()) return t;
    double v = g_.query(k);
    return std::isnan(v) ? "<unknown>" : std::to_string(v);
  }
  bool check(const std::string& k, const std::string& op, const std::string& v) const {
    std::string t = g_.queryText(k);
    if (!t.empty()) return op == "==" ? t == v : op == "!=" ? t != v : false;
    double a = g_.query(k), b = std::atof(v.c_str());
    if (std::isnan(a)) return false;
    if (v[0] == '$') b = vars_.count(v) ? vars_.at(v) : std::nan("");
    if (op == "==") return std::fabs(a - b) < 1e-3;
    if (op == "!=") return std::fabs(a - b) >= 1e-3;
    if (op == "<") return a < b;
    if (op == ">") return a > b;
    if (op == "<=") return a <= b;
    if (op == ">=") return a >= b;
    return false;
  }

  // Walks to a point with the WASD keys only, following the navigation grid.
  void walkTo(float x, float z, bool sneak, int timeout) {
    const char* keys[4] = {"W", "S", "A", "D"};
    Vector3 goal{x, g_.player().pos.y, z};
    std::vector<Vector3> path = g_.world().nav.findPath(g_.player().pos, goal);
    size_t i = 0;
    key("SHIFT", sneak);
    int left = timeout, still = 0;
    Vector3 last = g_.player().pos;
    while (left-- > 0 && g_.queryText("mode") == "play") {
      Vector3 p = g_.player().pos;
      while (i < path.size() && distXZ(p, path[i]) < 0.35f) i++;
      if (distXZ(p, goal) < 0.45f) break;
      Vector3 to = (i < path.size() ? path[i] : goal) - p;
      float l = std::max(0.01f, std::sqrt(to.x * to.x + to.z * to.z));
      key("W", to.z / l < -0.38f);
      key("S", to.z / l > 0.38f);
      key("A", to.x / l < -0.38f);
      key("D", to.x / l > 0.38f);
      tick();
      if (distXZ(last, g_.player().pos) < 0.004f) still++;
      else still = 0;
      last = g_.player().pos;
      if (still > 45) {  // hugging something: recompute
        path = g_.world().nav.findPath(g_.player().pos, goal);
        i = 0;
        still = 0;
      }
    }
    for (const char* k : keys) key(k, false);
    key("SHIFT", false);
    if (distXZ(g_.player().pos, goal) >= 0.9f) fail("did not reach the destination");
  }

  // Sneaks up on a moving guard, still with the keys only.
  void stalk(const std::string& guard, float reach, int timeout) {
    key("SHIFT", true);
    while (timeout-- > 0 && g_.queryText("mode") == "play" && !(g_.query(guard + ".dist") <= reach)) {
      Vector3 p = g_.player().pos, goal{(float)g_.query(guard + ".x"), (float)g_.query(guard + ".y"), (float)g_.query(guard + ".z")};
      std::vector<Vector3> path = g_.world().nav.findPath(p, goal);
      size_t i = 0;
      while (i < path.size() && distXZ(p, path[i]) < 0.35f) i++;
      Vector3 to = (i < path.size() ? path[i] : goal) - p;
      float l = std::max(0.01f, std::sqrt(to.x * to.x + to.z * to.z));
      key("W", to.z / l < -0.38f);
      key("S", to.z / l > 0.38f);
      key("A", to.x / l < -0.38f);
      key("D", to.x / l > 0.38f);
      tick();
    }
    for (const char* k : {"W", "S", "A", "D", "SHIFT"}) key(k, false);
    if (!(g_.query(guard + ".dist") <= reach)) fail("could not get close to " + guard);
  }

  // The picture must contain something: many colours (the 2D screens have fewer) and a minimum of light.
  void checkPicture(size_t minColours) {
    g_.draw();
    Image img = g_.renderer().captureInternal();
    std::map<int, int> hist;
    double sum = 0;
    const unsigned char* d = (const unsigned char*)img.data;
    for (int i = 0; i < img.width * img.height; i++) {
      hist[(d[i * 3] >> 3) << 10 | (d[i * 3 + 1] >> 3) << 5 | (d[i * 3 + 2] >> 3)]++;
      sum += d[i * 3] + d[i * 3 + 1] + d[i * 3 + 2];
    }
    double mean = sum / (img.width * img.height * 3);
    std::printf("picture: %d colours, mean %.1f\n", (int)hist.size(), mean);
    if (img.width != Renderer::W || img.height != Renderer::H) fail("unexpected internal resolution");
    if (hist.size() < minColours) fail("picture has too few colours: " + std::to_string(hist.size()));
    if (mean < 6) fail("picture is too dark");
    UnloadImage(img);
  }

  void save(const std::string& name) {
    if (out_.empty()) return;
    g_.draw();
    Image img = g_.renderer().captureInternal();
    ExportImage(img, (out_ + "/" + name + ".png").c_str());
    UnloadImage(img);
    std::ofstream(out_ + "/" + name + ".json") << g_.stateJson();
  }

  // --- fingers. Points of the picture are in 320x240 coordinates.
  Vector2 onScreen(float x, float y) const {
    Rectangle v = g_.renderer().viewport();
    return {v.x + x * v.width / Renderer::W, v.y + y * v.height / Renderer::H};
  }
  int button(const std::string& n) {
    static const std::map<std::string, int> m = {{"fire", ActFire}, {"use", ActUse},       {"crouch", ActCrouch}, {"knock", ActKnock},
                                                 {"view", ActView}, {"ration", ActRation}, {"box", ActBox},       {"pause", ActPause}};
    auto it = m.find(n);
    if (it == m.end()) return fail("unknown button " + n), ActFire;
    return it->second;
  }
  void touchFor(int finger, Vector2 at, int frames) {
    g_.touch().setFinger(finger, at);
    ticks(frames);
    g_.touch().liftFinger(finger);
    ticks(3);
  }
  void screen(const std::string& name) {
    Image img = g_.debugScreen();
    if (img.width < 2) fail("cannot read the screen");
    if (!out_.empty()) ExportImage(img, (out_ + "/" + name + ".png").c_str());
    UnloadImage(img);
  }

  bool execTouch(const std::vector<std::string>& a) {
    const std::string& c = a[0];
    if (c == "touch") g_.enableTouch(a[1] == "on");
    else if (c == "tap") touchFor(1, onScreen(num(a, 1), num(a, 2)), 4);
    else if (c == "tapbutton") tick(), touchFor(2, g_.touch().buttonCentre(button(a[1])), 4);
    else if (c == "holdbutton") tick(), touchFor(2, g_.touch().buttonCentre(button(a[1])), (int)(num(a, 2) * 60));
    else if (c == "stick") {  // stick DX DY SECONDS, deflection from -1 to 1
      tick();
      Vector2 s = g_.touch().stickCentre();
      float r = g_.touch().stickRadius();
      touchFor(3, {s.x + num(a, 1) * r, s.y + num(a, 2) * r}, (int)(num(a, 3) * 60));
    } else if (c == "drag") {  // drag DX DY SECONDS, in points, from the middle of the picture
      Vector2 p = onScreen(160, 130);
      int n = std::max(1, (int)(num(a, 3) * 60));
      for (int i = 0; i <= n; i++) {
        g_.touch().setFinger(4, {p.x + num(a, 1) * pointScale() * i / n, p.y + num(a, 2) * pointScale() * i / n});
        tick();
      }
      g_.touch().liftFinger(4);
      tick();
    } else if (c == "screen") screen(a[1]);
    else if (c == "givebox") g_.debugGiveBox();
    else return false;
    return true;
  }

  void exec(const std::vector<std::string>& a) {
    if (execTouch(a)) return;
    const std::string& c = a[0];
    if (c == "wait") ticks((int)(num(a, 1) * 60));
    else if (c == "press") {
      key(a[1], true);
      ticks(3);
      key(a[1], false);
      ticks(3);
    } else if (c == "hold") {
      key(a[1], true);
      ticks((int)(num(a, 2) * 60));
      key(a[1], false);
      tick();
    } else if (c == "down") key(a[1], true);
    else if (c == "up") key(a[1], false);
    else if (c == "goto") walkTo(num(a, 1), num(a, 2), a.size() > 3 && a[3] == "sneak", 60 * 60);
    else if (c == "stalk") stalk(a[1], num(a, 2, 1.0f), (int)(num(a, 3, 20) * 60));
    else if (c == "set") vars_["$" + a[1]] = g_.query(a[2]);
    else if (c == "expect") {
      checks_++;
      if (!check(a[1], a[2], a[3])) fail("value is " + actual(a[1]));
    } else if (c == "until") {  // until KEY OP VALUE SECONDS
      checks_++;
      int left = (int)(num(a, 4, 10) * 60);
      while (!check(a[1], a[2], a[3]) && left-- > 0) tick();
      if (!check(a[1], a[2], a[3])) fail("timeout, value is " + actual(a[1]));
    } else if (c == "picture") {
      checks_++;
      checkPicture(a.size() > 1 ? (size_t)num(a, 1) : 60);
    } else if (c == "screenshot") save(a[1]);
    else if (c == "print") std::printf("%s = %s\n", a[1].c_str(), actual(a[1]).c_str());
    else if (c == "play") g_.debugSkipToPlay();
    else if (c == "teleport") g_.debugTeleport(num(a, 1), num(a, 2), num(a, 3));
    else if (c == "guard") g_.debugSetGuard(a[1], num(a, 2), num(a, 3), num(a, 4), a.size() > 5 && a[5] == "freeze");
    else if (c == "noguards") g_.debugRemoveGuards();
    else if (c == "invincible") g_.debugInvincible(true);
    else if (c == "timeleft") g_.debugMissionTime(num(a, 1));
    else fail("unknown command " + c);
  }

  Game& g_;
  std::string out_, where_;
  std::map<std::string, double> vars_;
  bool failed_ = false;
  int checks_ = 0;
  long frame_ = 0;
};

}  // namespace

int runTestScript(Game& game, const std::string& path, const std::string& outDir) { return Runner(game, outDir).run(path); }
