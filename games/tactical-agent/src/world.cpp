#include "world.hpp"

#include <algorithm>
#include <map>
#include <sstream>
#include <tuple>

using namespace eng;

namespace {

constexpr uint32_t SolidLight = 64;  // casts shadows in the light bake
constexpr uint32_t kOpaque = SolidFull | SolidLight;
constexpr float kDoorH = 2.35f;

using Spans = std::vector<std::pair<float, float>>;

// Static geometry grouped by texture, cut behaviour and 10 m chunk.
class Batches {
 public:
  MeshBuilder& get(Texture2D t, Cut cut, float x, float z) {
    auto& e = map_[{t.id, (int)cut, (int)(x / 10) + (int)(z / 10) * 64}];
    e.first = t;
    return e.second;
  }
  void flush(Scene& scene, const std::function<Vector3(Vector3, Vector3)>& light) {
    for (auto& [key, e] : map_) {
      if (e.second.empty()) continue;
      e.second.bake(light);
      Entity ent;
      ent.mesh = e.second.upload();
      ent.tex = e.first;
      ent.params.shade = Shade::Baked;
      ent.params.cut = (Cut)std::get<1>(key);
      Vector3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
      for (const Vertex& v : e.second.verts) lo = Vector3Min(lo, v.pos), hi = Vector3Max(hi, v.pos);
      ent.cullCenter = (lo + hi) * 0.5f;
      ent.cullRadius = Vector3Distance(lo, hi) * 0.5f;
      scene.add(ent);
    }
  }

 private:
  std::map<std::tuple<unsigned, int, int>, std::pair<Texture2D, MeshBuilder>> map_;
};

Color tintOf(const std::string& c) {
  if (c == "blue") return {70, 104, 146, 255};
  if (c == "rust") return {158, 84, 54, 255};
  if (c == "green") return {78, 118, 88, 255};
  if (c == "yellow") return {196, 156, 52, 255};
  if (c == "red") return {168, 60, 48, 255};
  return {118, 126, 130, 255};
}

Vector3 parseVec(const std::string& s) {
  Vector3 v{1, 1, 1};
  std::sscanf(s.c_str(), "%f,%f,%f", &v.x, &v.y, &v.z);
  return v;
}
std::string spaced(std::string s) {
  std::replace(s.begin(), s.end(), '_', ' ');
  return s;
}

Mesh shaftMesh(float h, float r0, float r1, Vector3 col) {
  MeshBuilder m;
  float k = 1.0f / std::max({col.x, col.y, col.z, 0.01f});
  Color top{(unsigned char)(127 * col.x * k), (unsigned char)(127 * col.y * k), (unsigned char)(127 * col.z * k), 46};
  Color bot = top;
  bot.a = 0;
  for (int i = 0; i < 10; i++) {
    float a0 = kTau * i / 10, a1 = kTau * (i + 1) / 10;
    Vector3 d0{std::sin(a0), 0, std::cos(a0)}, d1{std::sin(a1), 0, std::cos(a1)};
    Vertex a{d0 * r1 + Vector3{0, -h, 0}, d0, {0, 0}, bot}, b{d1 * r1 + Vector3{0, -h, 0}, d1, {1, 0}, bot};
    Vertex c{d1 * r0, d1, {1, 1}, top}, d{d0 * r0, d0, {0, 1}, top};
    m.tri(a, b, c);
    m.tri(a, c, d);
  }
  return m.upload();
}

}  // namespace

bool World::inVent(Vector3 p) const { return p.y < 0.5f && roomAt(p) == ventRoom_; }

Door* World::nearestDoor(Vector3 p, float maxDist) {
  Door* best = nullptr;
  for (Door& d : doors) {
    float k = distXZ(d.pos, p);
    if (k < maxDist) maxDist = k, best = &d;
  }
  return best;
}

bool World::load(const std::string& text, const Assets& as, std::string& error) {
  a_ = &as;
  file = parseLevel(text);
  if (!file.error.empty()) {
    error = file.error;
    return false;
  }
  const int W = file.width, D = file.depth;
  col.reset((float)W, (float)D);

  for (const RoomInfo& r : file.rooms) {
    RoomStyle s;
    s.label = spaced(r.rec.optStr("label", r.name));
    s.height = r.rec.opt("h", 3.6f);
    s.pitch = r.rec.opt("pitch", 56);
    s.dist = r.rec.opt("dist", 11.5f);
    s.ambient = parseVec(r.rec.optStr("amb", ".2,.25,.28"));
    styles.push_back(s);
  }

  // --------------------------------------------------- cell classification
  enum Kind : char { Rock, Open, Vent, Passage, Doorway };
  std::vector<char> kind(W * D, Rock);
  std::vector<std::string> floorTex(W * D);
  auto idx = [&](int x, int z) { return z * W + x; };
  for (int i = 0; i < W * D; i++)
    if (file.cells[i] >= 0) kind[i] = Open;
  auto fill = [&](const LevelRecord& r, size_t a0, const std::function<void(int, int)>& fn) {
    for (int z = (int)r.num(a0 + 1); z < (int)(r.num(a0 + 1) + r.num(a0 + 3)); z++)
      for (int x = (int)r.num(a0); x < (int)(r.num(a0) + r.num(a0 + 2)); x++)
        if (x >= 0 && z >= 0 && x < W && z < D) fn(x, z);
  };
  for (const LevelRecord& r : file.records) {
    if (r.kind == "vent")
      fill(r, 0, [&](int x, int z) {
        kind[idx(x, z)] = Vent;
        file.cells[idx(x, z)] = 1000;  // ducts are their own area
      });
    if (r.kind == "passage") fill(r, 0, [&](int x, int z) { kind[idx(x, z)] = Passage; });
    if (r.kind == "door") fill(r, 1, [&](int x, int z) { kind[idx(x, z)] = Doorway; });
    if (r.kind == "floor") fill(r, 1, [&](int x, int z) { if (kind[idx(x, z)] == Open) floorTex[idx(x, z)] = r.str(0); });
  }
  // A passage belongs to the nearest room, for its style and name.
  for (int z = 0; z < D; z++)
    for (int x = 0; x < W; x++) {
      if (kind[idx(x, z)] != Passage) continue;
      int best = 1 << 30;
      for (size_t r = 0; r < file.rooms.size(); r++) {
        const auto& q = file.rooms[r];
        int dx = std::max({(int)q.x - x, 0, x - (int)(q.x + q.w) + 1}), dz = std::max({(int)q.z - z, 0, z - (int)(q.z + q.d) + 1});
        if (dx + dz < best) best = dx + dz, file.cells[idx(x, z)] = (int)r;
      }
    }
  ventRoom_ = (int)styles.size();
  styles.push_back({"CONDUIT", kVentHeight, 56, 9, {.22f, .27f, .29f}});
  for (int& c : file.cells)
    if (c == 1000) c = ventRoom_;
  auto roomOf = [&](int x, int z) { return file.roomAt(x, z); };
  auto kindAt = [&](int x, int z) { return (x < 0 || z < 0 || x >= W || z >= D) ? Rock : (Kind)kind[idx(x, z)]; };
  auto spans = [&](int x, int z) -> Spans {
    switch (kindAt(x, z)) {
      case Rock: return {{0.0f, 99.0f}};
      case Vent: return {{kVentHeight, 99.0f}};
      case Passage: return {{0.0f, kDeckY}, {kDeckY + 2.2f, 99.0f}};
      case Doorway: return {{kDoorH, 99.0f}};
      default: return {{styles[roomOf(x, z)].height, 99.0f}};
    }
  };

  // ------------------------------------------------------------- collision
  for (int z = 0; z < D; z++)
    for (int x = 0; x < W; x++) {
      Kind k = kindAt(x, z);
      if (k == Rock) {
        bool edge = false;
        for (int j = -1; j <= 1; j++)
          for (int i = -1; i <= 1; i++) edge |= kindAt(x + i, z + j) != Rock;
        if (!edge) continue;
        int x1 = x + 1;  // merge the run
        while (x1 < W && kindAt(x1, z) == Rock) x1++;
        col.add(Solid{{{(float)x, 0, (float)z}, {(float)x1, 9, z + 1.0f}}, kOpaque});
        x = x1 - 1;
      } else if (k == Vent) {
        col.add(Solid{{{(float)x, kVentHeight, (float)z}, {x + 1.0f, 9, z + 1.0f}}, kOpaque});
        col.setGround(x, z, SurfMetal);
      } else if (k == Doorway) {
        col.add(Solid{{{(float)x, kDoorH, (float)z}, {x + 1.0f, 9, z + 1.0f}}, kOpaque});
      } else if (k == Passage) {
        col.add(Solid{{{(float)x, 0, (float)z}, {x + 1.0f, kDeckY, z + 1.0f}}, kOpaque | SolidFloor, SurfMetal});
        col.add(Solid{{{(float)x, kDeckY + 2.2f, (float)z}, {x + 1.0f, 9, z + 1.0f}}, kOpaque});
      }
      if (k == Open) {
        std::string f = floorTex[idx(x, z)];
        if (f.empty()) f = file.rooms[roomOf(x, z)].rec.optStr("floor", "slab");
        if (f == "plate" || f == "grate") col.setGround(x, z, SurfMetal);
      }
    }

  // ------------------------------------------------- floors, walls, ceilings
  Batches b;
  for (int z = 0; z < D; z++)
    for (int x = 0; x < W; x++) {
      Kind k = kindAt(x, z);
      float fx = (float)x, fz = (float)z;
      Vector2 uvo{fx / 2.0f, fz / 2.0f};
      if (k == Open || k == Doorway || k == Vent) {
        const RoomStyle& st = styles[roomOf(x, z)];
        std::string f = floorTex[idx(x, z)];
        Texture2D tex = k == Vent ? as.duct : k == Doorway ? as.plate : as.floor(!f.empty() ? f : file.rooms[roomOf(x, z)].rec.optStr("floor", "slab"));
        Color tint = kNeutral;
        if (f == "grate") {  // see-through grating over a dark pit
          b.get(as.cap, Cut::None, fx, fz).patch({fx, -0.35f, fz + 1}, {1, 0, 0}, {0, 0, -1}, 1, 1, kNeutral);
        }
        float tile = (f == "grate" || f == "hazard") ? 1.0f : 2.0f;
        b.get(tex, Cut::None, fx, fz).patch({fx, 0, fz + 1}, {1, 0, 0}, {0, 0, -1}, k == Vent ? 0.5f : 1.0f, tile, tint,
                                            {fx / tile, (fz + 1) / tile});
        float h = k == Vent ? kVentHeight : k == Doorway ? kDoorH : st.height;
        b.get(k == Vent ? as.duct : as.ceiling, Cut::None, fx, fz).patch({fx, h, fz}, {1, 0, 0}, {0, 0, 1}, k == Vent ? 0.5f : 1.0f, 2.0f, tint, uvo);
      }
      if (k == Passage) {
        b.get(as.plate, Cut::None, fx, fz).patch({fx, kDeckY, fz + 1}, {1, 0, 0}, {0, 0, -1}, 1, 2, kNeutral, uvo);
        b.get(as.ceiling, Cut::None, fx, fz).patch({fx, kDeckY + 2.2f, fz}, {1, 0, 0}, {0, 0, 1}, 1, 2, kNeutral, uvo);
      }
      // Dark cap closing cut walls.
      if (k == Rock || k == Vent) {
        bool edge = false;
        for (int j = -2; j <= 2; j++)
          for (int i = -2; i <= 2; i++) {
            Kind n = kindAt(x + i, z + j);
            edge |= n != Rock;
          }
        if (edge) b.get(as.cap, Cut::Cap, fx, fz).patch({fx, 7.0f, fz + 1}, {1, 0, 0}, {0, 0, -1}, 0.5f, 1, {128, 128, 128, 255});
      }
      // Vertical faces: solid on this side, open on the other.
      const int dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (auto& d : dirs) {
        int nx = x + d[0], nz = z + d[1];
        Kind nk = kindAt(nx, nz);
        if (nk == Rock) continue;
        Spans mine = spans(x, z), other = spans(nx, nz);
        int room = roomOf(nx, nz);
        const std::string wallName = nk == Vent ? "" : file.rooms[room].rec.optStr("wall", "concrete");
        WallStyle ws = as.wall(wallName);
        for (auto [s0, s1] : mine) {
          // Subtract the neighbour's solid spans (they are sorted).
          float y = s0;
          auto emit = [&](float y0, float y1) {
            if (y1 - y0 < 0.02f || y0 > 20) return;
            auto piece = [&](float a, float c, Texture2D t, float mptV, float vBase) {
              if (c - a < 0.02f) return;
              Vector3 o, du;
              if (d[1] == 1) o = {fx, a, fz + 1}, du = {1, 0, 0};
              else if (d[1] == -1) o = {fx + 1, a, fz}, du = {-1, 0, 0};
              else if (d[0] == 1) o = {fx + 1, a, fz + 1}, du = {0, 0, -1};
              else o = {fx, a, fz}, du = {0, 0, 1};
              float along = d[1] != 0 ? o.x * (d[1] > 0 ? 1.0f : -1.0f) : o.z * (d[0] > 0 ? -1.0f : 1.0f);
              MeshBuilder tmp;
              tmp.patch(o, du, {0, c - a, 0}, 1.25f, 1.0f);
              for (Vertex& v : tmp.verts) v.uv = {along / 2.0f + v.uv.x / 2.0f, 1.0f - (v.pos.y - vBase) / mptV};
              MeshBuilder& dst = b.get(t, Cut::Wall, fx, fz);
              dst.verts.insert(dst.verts.end(), tmp.verts.begin(), tmp.verts.end());
            };
            if (nk == Vent || (kindAt(x, z) == Vent && y1 < 1.3f)) {
              piece(y0, y1, as.duct, 2.0f, 0);
              return;
            }
            piece(y0, std::min(y1, 1.25f), ws.low, 1.25f, 0);
            piece(std::max(y0, 1.25f), y1, ws.high, 2.0f, 1.25f);
          };
          for (auto [o0, o1] : other) {
            if (o0 > y) emit(y, std::min(s1, o0));
            y = std::max(y, o1);
            if (y >= s1) break;
          }
        }
      }
    }

  // Frame around each duct opening so the player notices it.
  for (int z = 1; z < D - 1; z++)
    for (int x = 1; x < W - 1; x++) {
      if (kindAt(x, z) != Vent) continue;
      const int dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (auto& d : dirs) {
        if (kindAt(x + d[0], z + d[1]) != Open) continue;
        Vector3 c{x + 0.5f + d[0] * 0.52f, 0, z + 0.5f + d[1] * 0.52f};
        bool ax = d[1] != 0;
        MeshBuilder& m = b.get(as.hazard, Cut::None, c.x, c.z);
        auto bar = [&](float off, float y, float w, float h) {
          m.box(ax ? Vector3{c.x + off, y, c.z} : Vector3{c.x, y, c.z + off}, ax ? Vector3{w, h, 0.07f} : Vector3{0.07f, h, w}, 0.5f);
        };
        bar(0, kVentHeight + 0.05f, 1.2f, 0.12f);
        bar(-0.55f, 0.36f, 0.1f, 0.72f);
        bar(0.55f, 0.36f, 0.1f, 0.72f);
      }
    }

  // ------------------------------------------------------------------ props
  auto solid = [&](Vector3 base, Vector3 size, uint32_t flags = kOpaque, int mat = SurfConcrete) {
    return col.add(Solid{boxAt(base, size), flags, mat});
  };
  auto add = [&](Texture2D t, Cut cut, const MeshBuilder& m, Vector3 pos, float yawDeg) {
    b.get(t, cut, pos.x, pos.z).append(m, MatrixMultiply(MatrixRotateY(yawDeg * DEG2RAD), MatrixTranslate(pos.x, pos.y, pos.z)));
  };
  auto deckEdge = [&](int x, int z) {  // true when a railing is needed towards (x, z)
    for (const LevelRecord& r : file.records)
      if (r.kind == "catwalk" || r.kind == "passage" || r.kind == "ramp") {
        if (x >= (int)r.num(0) && x < (int)(r.num(0) + r.num(2)) && z >= (int)r.num(1) && z < (int)(r.num(1) + r.num(3))) return false;
      }
    return kindAt(x, z) != Rock;
  };

  for (const LevelRecord& r : file.records) {
    const std::string type = r.str(0);
    if (r.kind == "player") {
      playerStart = {r.num(0), 0, r.num(1)};
      playerYaw = r.opt("yaw", 0) * DEG2RAD;
    } else if (r.kind == "checkpoint") {
      checkpoints.push_back({r.str(0), {r.num(1), 0, r.num(2)}, r.num(3) * DEG2RAD});
    } else if (r.kind == "reinforce") {
      reinforcements.push_back({r.num(0), 0, r.num(1)});
    } else if (r.kind == "item") {
      ItemType t = type == "ration" ? ItemType::Ration : type == "suppressor" ? ItemType::Suppressor
                 : type == "card" ? ItemType::Card : type == "box" ? ItemType::Box : ItemType::Ammo;
      items.push_back({t, {r.num(1), r.opt("y", 0), r.num(2)}});
    } else if (r.kind == "camera") {
      cameras.push_back({r.str(0), {r.num(1), r.num(2), r.num(3)}, r.opt("yaw", 0) * DEG2RAD, r.opt("sweep", 35) * DEG2RAD});
    } else if (r.kind == "guard") {
      GuardSpawn g;
      g.name = r.str(0);
      float y = r.opt("y", 0);
      g.pos = {r.num(1), y, r.num(2)};
      g.yaw = r.opt("yaw", 0) * DEG2RAD;
      for (size_t i = 3; i < r.args.size(); i++) {
        float v[4] = {0, 0, 0, 0};
        int n = std::sscanf(r.args[i].c_str(), "%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3]);
        g.route.push_back({{v[0], y, v[1]}, v[2], v[3] * DEG2RAD, n > 3});
      }
      guards.push_back(g);
    } else if (r.kind == "light") {
      PointLight l;
      l.pos = {r.num(0), r.num(1), r.num(2)};
      l.color = Vector3{r.num(3), r.num(4), r.num(5)} * 1.55f;
      l.radius = r.num(6) * 1.15f;
      lights.push_back(l);
      bool shaft = r.has("shaft");
      if (shaft || r.has("lamp")) {
        MeshBuilder m;
        Color c = mixColor({255, 255, 255, 255}, {(unsigned char)std::min(255.0f, l.color.x * 130), (unsigned char)std::min(255.0f, l.color.y * 130), (unsigned char)std::min(255.0f, l.color.z * 130), 255}, 0.5f);
        m.box({0, 0.02f, 0}, {1.15f, 0.07f, 0.24f}, 1, c);
        Entity e;
        e.mesh = m.upload();
        e.tex = as.lamp;
        e.pos = {l.pos.x, l.pos.y + 0.2f, l.pos.z};
        e.params.shade = Shade::Unlit;
        e.params.cut = Cut::Xray;
        e.lowCameraOnly = true;
        e.cullRadius = 1;
        scene.add(e);
        lamps_.push_back(l.pos);
      }
      if (shaft) {
        Entity e;
        e.mesh = shaftMesh(l.pos.y, 0.45f, 2.3f, l.color);
        e.tex = {};
        e.pos = {l.pos.x, l.pos.y + 0.1f, l.pos.z};
        e.params.shade = Shade::Unlit;
        e.params.blend = Blend::Additive;
        e.params.doubleSided = true;
        e.cullRadius = 5;
        e.cullCenter = {0, -2, 0};
        scene.add(e);
      }
    } else if (r.kind == "door") {
      Door d;
      d.name = r.str(0);
      float x = r.num(1), z = r.num(2), w = r.num(3), dd = r.num(4);
      d.alongX = w >= dd;
      d.width = std::max(w, dd);
      d.pos = {x + w / 2, 0, z + dd / 2};
      d.locked = r.opt("lock", 0) > 0;
      d.solid = solid(d.pos, {d.alongX ? w : 0.3f, kDoorH, d.alongX ? 0.3f : dd}, SolidFull | SolidDoor);
      for (int s = 0; s < 2; s++) {
        MeshBuilder m;
        float half = d.width / 2;
        m.boxFit({0, kDoorH / 2, 0}, {d.alongX ? half : 0.18f, kDoorH, d.alongX ? 0.18f : half});
        Entity e;
        e.mesh = m.upload();
        e.tex = d.locked ? as.vault : as.door;
        e.params.shade = Shade::Lit;
        e.params.cut = Cut::Wall;
        e.cullRadius = 2;
        e.cullCenter = {0, 1.2f, 0};
        d.leaf[s] = &scene.add(e);
      }
      // status light above the door
      doors.push_back(d);
    } else if (r.kind == "catwalk") {
      int x0 = (int)r.num(0), z0 = (int)r.num(1), w = (int)r.num(2), dd = (int)r.num(3);
      solid({x0 + w / 2.0f, kDeckY - 0.12f, z0 + dd / 2.0f}, {(float)w, 0.12f, (float)dd}, SolidFull | SolidFloor, SurfMetal);
      for (int z = z0; z < z0 + dd; z++)
        for (int x = x0; x < x0 + w; x++) {
          MeshBuilder& g = b.get(as.grate, Cut::Xray, (float)x, (float)z);
          g.patch({(float)x, kDeckY, z + 1.0f}, {1, 0, 0}, {0, 0, -1}, 1, 0.5f);
          b.get(as.grate, Cut::None, (float)x, (float)z).patch({(float)x, kDeckY - 0.1f, (float)z}, {1, 0, 0}, {0, 0, 1}, 1, 0.5f);
          const int dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
          for (auto& d : dirs) {
            MeshBuilder& m = b.get(as.metal, Cut::Xray, (float)x, (float)z);
            bool ax = d[1] != 0;
            Vector3 c{x + 0.5f + d[0] * 0.5f, kDeckY, z + 0.5f + d[1] * 0.5f};
            if (kindAt(x + d[0], z + d[1]) == Rock || deckEdge(x + d[0], z + d[1])) {
              m.box({c.x, kDeckY - 0.07f, c.z}, ax ? Vector3{1, 0.18f, 0.08f} : Vector3{0.08f, 0.18f, 1}, 1, {150, 130, 60, 255});
            }
            if (!deckEdge(x + d[0], z + d[1])) continue;
            m.box({c.x, kDeckY + 1.0f, c.z}, ax ? Vector3{1, 0.05f, 0.05f} : Vector3{0.05f, 0.05f, 1}, 1, {170, 150, 70, 255});
            m.box({c.x, kDeckY + 0.55f, c.z}, ax ? Vector3{1, 0.035f, 0.035f} : Vector3{0.035f, 0.035f, 1}, 1, {150, 130, 64, 255});
            m.box({c.x - (ax ? 0.48f : 0), kDeckY + 0.5f, c.z - (ax ? 0 : 0.48f)}, {0.05f, 1.0f, 0.05f}, 1, {150, 130, 64, 255});
            solid({c.x, kDeckY - 0.1f, c.z}, ax ? Vector3{1, 1.15f, 0.06f} : Vector3{0.06f, 1.15f, 1}, SolidMove);
          }
        }
      // legs
      for (int z = z0; z < z0 + dd; z += 4)
        for (int x = x0; x < x0 + w; x += 6)
          if (kindAt(x, z) == Open) b.get(as.metal, Cut::Xray, (float)x, (float)z).box({x + 0.08f, kDeckY / 2, z + 0.08f}, {0.12f, kDeckY, 0.12f}, 1, {110, 104, 80, 255});
    } else if (r.kind == "ramp") {
      float x0 = r.num(0), z0 = r.num(1), x1 = x0 + r.num(2), z1 = z0 + r.num(3);
      bool north = r.optStr("dir") == "north";
      float y0 = r.opt("y0", 0), y1 = r.opt("y1", kDeckY);
      col.add(Ramp{x0, z0, x1, z1, north ? RampDir::NegZ : RampDir::PosZ, y0, y1, SurfMetal});
      int steps = (int)((z1 - z0) * 2);
      MeshBuilder& t = b.get(as.plate, Cut::Xray, x0, z0);
      MeshBuilder& m = b.get(as.metal, Cut::Xray, x0, z0);
      for (int i = 0; i < steps; i++) {
        float y = mixf(y0, y1, (i + 1.0f) / steps), dz = (z1 - z0) / steps;
        float z = north ? z1 - (i + 0.5f) * dz : z0 + (i + 0.5f) * dz;
        t.box({(x0 + x1) / 2, y - 0.04f, z}, {x1 - x0, 0.08f, dz + 0.06f}, 2, kNeutral);
        for (float x : {x0 + 0.04f, x1 - 0.04f}) {
          m.box({x, y / 2, z}, {0.06f, std::max(0.1f, y), dz}, 2, {100, 108, 108, 255});
          m.box({x, y + 0.95f, z}, {0.05f, 0.06f + (y1 - y0) / steps, dz}, 1, {170, 150, 70, 255});
          if (i % 3 == 0) m.box({x, y + 0.48f, z}, {0.045f, 0.95f, 0.045f}, 1, {150, 130, 64, 255});
          col.add(Solid{{{x - 0.05f, 0, z - dz / 2}, {x + 0.05f, y + 1.0f, z + dz / 2}}, SolidMove | (y > 1.0f ? SolidSight : 0u)});
        }
      }
      float zt = north ? z0 + 0.05f : z1 - 0.05f;
      solid({(x0 + x1) / 2, 0, zt}, {x1 - x0, y1 - 0.3f, 0.1f}, kOpaque);
      b.get(as.metal, Cut::Xray, x0, z0).box({(x0 + x1) / 2, (y1 - 0.2f) / 2, zt}, {x1 - x0, y1 - 0.2f, 0.06f}, 2);
    } else if (r.kind == "sign") {
      Color bg{34, 40, 44, 255}, fg{214, 220, 214, 255};
      std::string c = r.optStr("color");
      if (c == "yellow") bg = {186, 148, 36, 255}, fg = {26, 24, 20, 255};
      if (c == "red") bg = {150, 36, 28, 255}, fg = {236, 226, 206, 255};
      if (c == "green") bg = {28, 104, 62, 255}, fg = {226, 236, 226, 255};
      Canvas cv = Assets::sign(spaced(r.str(0)), bg, fg);
      Texture2D t = cv.upload(false);
      ownTex_.push_back(t);
      float w = r.opt("w", 2), h = w * cv.h() / cv.w();
      Vector3 p{r.num(1), r.num(2), r.num(3)};
      MeshBuilder m;
      m.quad({-w / 2, -h / 2, 0}, {w / 2, -h / 2, 0}, {w / 2, h / 2, 0}, {-w / 2, h / 2, 0}, {150, 150, 150, 255});
      float yaw = r.str(4) == "south" ? 0 : r.str(4) == "east" ? 90 : r.str(4) == "west" ? -90 : 180;
      p = p + yawDir(yaw * DEG2RAD) * 0.02f;
      add(t, Cut::Wall, m, p, yaw);
    } else if (r.kind == "bomb") {
      bomb = {r.num(0), 0, r.num(1)};
      float y = 0.25f;
      solid({bomb.x, 0, bomb.z}, {1.5f, 1.15f, 0.9f}, kOpaque);
      MeshBuilder m, h, s, g;
      m.box({0, y + 0.1f, 0}, {1.5f, 0.2f, 0.9f}, 1);
      for (float x : {-0.42f, 0.0f, 0.42f}) h.cylinder({x, y + 0.2f, -0.12f}, 0.19f, 0.19f, 0.72f, 8, {170, 62, 48, 255});
      m.box({0, y + 0.52f, 0.18f}, {1.25f, 0.5f, 0.16f}, 1, {110, 112, 112, 255});
      m.box({0, y + 0.85f, -0.12f}, {1.4f, 0.07f, 0.5f}, 1, {90, 90, 90, 255});
      s.boxFit({-0.25f, y + 0.55f, 0.265f}, {0.5f, 0.26f, 0.02f}, {150, 150, 150, 255}, FaceSouth);
      g.boxFit({0.33f, y + 0.55f, 0.265f}, {0.26f, 0.26f, 0.02f}, kNeutral, FaceSouth);
      for (float x : {-0.5f, -0.1f, 0.3f}) h.tube({x, y + 0.75f, 0.28f}, {x + 0.2f, y + 0.34f, 0.3f}, 0.02f, 4, {190, 170, 40, 255});
      add(as.metal, Cut::None, m, bomb, 0);
      add(as.tank, Cut::None, h, bomb, 0);
      add(as.console, Cut::None, s, bomb, 0);
      add(as.gauge, Cut::None, g, bomb, 0);
    } else if (r.kind == "prop") {
      if (type == "pipe") {
        Vector3 p{r.num(1), r.num(2), r.num(3)}, q{r.num(4), r.num(5), r.num(6)};
        int n = std::max(1, (int)(Vector3Distance(p, q) / 5));
        for (int i = 0; i < n; i++) {
          Vector3 u = mix3(p, q, (float)i / n), v = mix3(p, q, (i + 1.0f) / n);
          b.get(as.pipe, Cut::Wall, (u.x + v.x) / 2, (u.z + v.z) / 2).tube(u, v, r.opt("r", 0.1f), 6, tintOf(r.optStr("color")));
        }
        continue;
      }
      Vector3 p{r.num(1), r.opt("y", 0), r.num(2)};
      float rot = r.opt("r", 0);
      MeshBuilder m, n, o;
      if (type == "crate") {
        float s = r.opt("s", 1.2f);
        m.boxFit({0, s / 2, 0}, {s, s, s}, kNeutral, FaceAll & ~FaceBottom);
        add(as.crate, Cut::None, m, p, rot);
        solid(p, {s, s, s});
      } else if (type == "container") {
        float len = r.opt("len", 6), h = 2.5f, w = 2.4f;
        bool ax = r.optStr("axis") == "x";
        Vector3 s{ax ? len : w, h, ax ? w : len};
        b.get(as.container, Cut::Xray, p.x, p.z).box({p.x, h / 2, p.z}, s, 2.5f, tintOf(r.optStr("color")), FaceAll & ~FaceBottom, 1.25f);
        MeshBuilder& e = b.get(as.metal, Cut::Xray, p.x, p.z);
        for (float i : {-1.0f, 1.0f})
          for (float j : {-1.0f, 1.0f})
            e.box({p.x + i * (s.x / 2 - 0.05f), h / 2, p.z + j * (s.z / 2 - 0.05f)}, {0.14f, h + 0.04f, 0.14f}, 1, mulColor(tintOf(r.optStr("color")), 0.8f));
        solid(p, s);
      } else if (type == "barrel") {
        Color t = hash2((int)(p.x * 10), (int)(p.z * 10), 7) > 0.5f ? Color{70, 108, 120, 255} : Color{150, 82, 50, 255};
        m.cylinder({0, 0, 0}, 0.30f, 0.30f, 0.95f, 8, t);
        add(as.barrel, Cut::None, m, p, p.x * 77);
        solid(p, {0.56f, 0.95f, 0.56f});
      } else if (type == "column") {
        m.box({0, 3.25f, 0}, {0.8f, 6.5f, 0.8f}, 2, kNeutral, FaceSides);
        add(as.concrete.high, Cut::Wall, m, p, 0);
        n.box({0, 0.6f, 0}, {0.9f, 1.2f, 0.9f}, 1, kNeutral, FaceSides | FaceTop);
        add(as.hazard, Cut::None, n, p, 0);
        solid(p, {0.9f, 6.5f, 0.9f});
      } else if (type == "tank") {
        float rad = r.opt("rad", 1.2f), h = r.opt("height", 3);
        m.cylinder({0, 0.2f, 0}, rad, rad, h - 0.5f, 12, kNeutral, false, 4, h / 2);
        m.cylinder({0, h - 0.3f, 0}, rad, rad * 0.55f, 0.35f, 12, kNeutral, true, 4, 0.3f);
        n.cylinder({0, 0, 0}, rad + 0.12f, rad + 0.12f, 0.22f, 12, {70, 74, 78, 255});
        o.boxFit({0, 1.3f, rad + 0.02f}, {0.5f, 0.5f, 0.1f}, kNeutral, FaceSouth);
        add(as.tank, Cut::Xray, m, p, 0);
        add(as.metal, Cut::None, n, p, 0);
        add(as.gauge, Cut::None, o, p, 0);
        solid(p, {rad * 1.75f, h, rad * 1.75f});
      } else if (type == "belt") {
        float len = r.opt("len", 10), w = 1.3f;
        Entity e;
        m.patch({-len / 2, 0.93f, w / 2}, {len, 0, 0}, {0, 0, -w}, 1.5f, w);
        m.patch({-len / 2, 0.62f, w / 2}, {len, 0, 0}, {0, 0.31f, 0}, 1.5f, w);
        e.mesh = m.upload();
        e.tex = as.belt;
        e.pos = p;
        e.params.shade = Shade::Lit;
        float dir = r.opt("dir", 1);
        e.update = [dir](Entity& en, float dt, float) { en.params.uvOffset.x = std::fmod(en.params.uvOffset.x - dir * dt * 0.62f, 1.0f); };
        scene.add(e);
        for (float s : {-1.0f, 1.0f}) n.box({0, 0.8f, s * (w / 2 + 0.05f)}, {len, 0.32f, 0.1f}, 1.5f, {100, 112, 104, 255});
        for (float x = -len / 2 + 0.3f; x < len / 2; x += 2.4f)
          for (float s : {-1.0f, 1.0f}) n.box({x, 0.32f, s * 0.6f}, {0.12f, 0.64f, 0.12f}, 1, {90, 98, 94, 255});
        for (float s : {-1.0f, 1.0f}) n.cylinder({s * len / 2, 0.55f, 0}, 0.2f, 0.2f, 0.4f, 6, {90, 90, 90, 255});
        add(as.metal, Cut::None, n, p, 0);
        solid({p.x, 0.60f, p.z}, {len, 0.36f, w + 0.2f}, SolidMove | SolidShot | SolidSight);
        belts_.push_back({p.x - len / 2, p.x + len / 2, p.z, dir});
      } else if (type == "press") {
        for (float s : {-1.0f, 1.0f}) m.box({0, 1.5f, s * 0.95f}, {2.0f, 3.0f, 0.5f}, 2);
        m.box({0, 2.65f, 0}, {2.0f, 0.9f, 1.4f}, 2, {112, 118, 112, 255});
        n.box({0, 3.25f, 0}, {1.1f, 0.5f, 1.1f}, 1);
        n.cylinder({0.5f, 3.4f, 0.7f}, 0.14f, 0.14f, 0.7f, 6);
        add(as.machine, Cut::Xray, m, p, 0);
        add(as.metal, Cut::Xray, n, p, 0);
        solid(p, {2.0f, 3.2f, 2.4f});
        MeshBuilder ram;
        ram.box({0, 0.25f, 0}, {1.5f, 0.5f, 1.2f}, 1, {128, 128, 128, 255});
        ram.cylinder({0, 0.5f, 0}, 0.16f, 0.16f, 1.4f, 6, {170, 170, 170, 255});
        Entity e;
        e.mesh = ram.upload();
        e.tex = as.metal;
        e.pos = {p.x, 1.6f, p.z};
        e.params.cut = Cut::Xray;
        e.cullRadius = 2;
        Press pr{p, r.opt("phase", 0), 0, &scene.add(e)};
        presses.push_back(pr);
      } else if (type == "console") {
        m.box({0, 0.45f, 0}, {1.7f, 0.9f, 0.7f}, 1, {110, 118, 124, 255}, FaceSides);
        n.quad({-0.85f, 0.9f, 0.35f}, {0.85f, 0.9f, 0.35f}, {0.85f, 1.35f, -0.25f}, {-0.85f, 1.35f, -0.25f}, {190, 190, 190, 255});
        o.box({0, 0.68f, -0.30f}, {1.7f, 1.34f, 0.12f}, 1, {110, 118, 124, 255});
        add(as.metal, Cut::None, m, p, rot);
        add(as.console, Cut::None, n, p, rot);
        add(as.metal, Cut::None, o, p, rot);
        bool side = std::fabs(std::sin(rot * DEG2RAD)) > 0.7f;
        solid(p, {side ? 0.8f : 1.7f, 1.3f, side ? 1.7f : 0.8f});
      } else if (type == "monitors") {
        float w = r.opt("w", 4);
        m.boxFit({0, 2.1f, 0}, {w, 1.3f, 0.3f}, {196, 196, 196, 255}, FaceSouth);
        n.boxFit({0, 2.1f, -0.02f}, {w + 0.1f, 1.4f, 0.3f}, {70, 74, 78, 255}, FaceAll);
        add(as.monitors, Cut::Wall, m, p, 0);
        add(as.metal, Cut::Wall, n, p, 0);
        lights.push_back({{p.x, 2.0f, p.z + 1.0f}, {0.25f, 0.75f, 0.6f}, 4.0f});
      } else if (type == "desk") {
        m.boxFit({0, 0.76f, 0}, {1.9f, 0.07f, 0.95f});
        for (float s : {-0.82f, 0.82f}) n.box({s, 0.37f, 0}, {0.1f, 0.74f, 0.85f}, 1, {90, 86, 80, 255});
        n.box({0.35f, 0.98f, -0.2f}, {0.42f, 0.36f, 0.32f}, 1, {120, 124, 120, 255});
        o.boxFit({0.35f, 0.99f, -0.03f}, {0.36f, 0.28f, 0.02f}, {230, 230, 230, 255}, FaceSouth);
        add(as.desk, Cut::None, m, p, rot);
        add(as.metal, Cut::None, n, p, rot);
        add(as.screen, Cut::None, o, p, rot);
        solid({p.x, 0.62f, p.z}, {1.9f, 0.18f, 0.95f});
        solid({p.x - 0.82f, 0, p.z}, {0.12f, 0.7f, 0.85f});
        solid({p.x + 0.82f, 0, p.z}, {0.12f, 0.7f, 0.85f});
      } else if (type == "rack" || type == "locker" || type == "vending") {
        Texture2D t = type == "rack" ? as.rack : type == "locker" ? as.locker : as.vending;
        float h = type == "locker" ? 1.95f : 2.05f, w = type == "vending" ? 1.0f : 0.85f;
        m.boxFit({0, h / 2, 0}, {w, h, 0.75f}, kNeutral, FaceSouth);
        n.boxFit({0, h / 2, 0}, {w, h, 0.749f}, {96, 104, 110, 255}, FaceAll & ~FaceSouth & ~FaceBottom);
        add(t, Cut::Xray, m, p, rot);
        add(as.metal, Cut::Xray, n, p, rot);
        solid(p, {w, h, 0.75f});
      } else if (type == "shelf") {
        float len = r.opt("len", 5);
        for (int k = 0; k < (int)(len / 2.5f); k++) {
          float z = -len / 2 + 1.25f + k * 2.5f;
          m.boxFit({0, 1.2f, z}, {0.9f, 2.4f, 2.48f}, kNeutral, FaceWest | FaceEast);
          n.boxFit({0, 1.2f, z}, {0.92f, 2.42f, 2.48f}, {110, 84, 56, 255}, FaceTop | FaceNorth | FaceSouth);
        }
        add(as.goods, Cut::Xray, m, p, 0);
        add(as.metal, Cut::Xray, n, p, 0);
        solid(p, {0.95f, 2.4f, len});
      } else if (type == "forklift") {
        m.box({0, 0.55f, -0.2f}, {1.0f, 0.6f, 1.5f}, 1);
        m.box({0, 1.0f, -0.75f}, {0.95f, 0.5f, 0.4f}, 1);
        n.box({0, 1.9f, -0.2f}, {1.0f, 0.07f, 1.2f}, 1, {70, 70, 70, 255});
        for (float x : {-0.46f, 0.46f})
          for (float z : {-0.75f, 0.35f}) n.box({x, 1.35f, z}, {0.06f, 1.1f, 0.06f}, 1, {70, 70, 70, 255});
        for (float x : {-0.28f, 0.28f}) {
          n.box({x, 1.05f, 0.68f}, {0.1f, 2.0f, 0.12f}, 1, {100, 100, 104, 255});
          n.box({x, 0.1f, 1.25f}, {0.12f, 0.06f, 1.1f}, 1, {100, 100, 104, 255});
        }
        n.box({0, 0.9f, -0.15f}, {0.5f, 0.12f, 0.5f}, 1, {50, 44, 40, 255});
        for (float x : {-0.5f, 0.5f})
          for (float z : {-0.65f, 0.35f}) o.box({x, 0.24f, z}, {0.2f, 0.48f, 0.48f}, 1, {44, 44, 46, 255});
        add(as.yellow, Cut::None, m, p, rot);
        add(as.metal, Cut::Xray, n, p, rot);
        add(as.pipe, Cut::None, o, p, rot);
        solid(p, {1.6f, 1.9f, 1.6f}, kOpaque & ~SolidSight);
        solid(p, {1.4f, 1.25f, 1.4f});
      } else if (type == "pallet") {
        m.patch({-0.6f, 0.14f, 0.6f}, {1.2f, 0, 0}, {0, 0, -1.2f}, 1.2f, 1.2f);
        n.box({0, 0.06f, 0}, {1.2f, 0.1f, 1.15f}, 1.2f, {70, 70, 70, 255});
        add(as.wood, Cut::None, n, p, rot);
        add(as.wood, Cut::None, m, p, rot);
      } else if (type == "gate") {
        float w = r.opt("w", 5);
        m.box({0, 1.9f, -0.06f}, {w, 3.8f, 0.1f}, 2, kNeutral, FaceNorth);
        n.box({0, 3.95f, -0.1f}, {w + 0.6f, 0.3f, 0.2f}, 1);
        add(as.gate, Cut::Wall, m, p, 0);
        add(as.hazard, Cut::Wall, n, p, 0);
      } else if (type == "fan") {
        float y = r.num(2), z = r.num(3);
        Vector3 c{r.num(1), y, z};
        m.boxFit({0, 0, 0.03f}, {1.7f, 1.7f, 0.1f}, {34, 36, 38, 255}, FaceSouth);
        for (float i : {-0.85f, 0.85f}) {
          n.box({i, 0, 0.12f}, {0.14f, 1.84f, 0.24f}, 1);
          n.box({0, i, 0.12f}, {1.84f, 0.14f, 0.24f}, 1);
        }
        add(as.cap, Cut::Wall, m, c, 0);
        add(as.metal, Cut::Wall, n, c, 0);
        MeshBuilder bl;
        for (int i = 0; i < 4; i++) {
          float a = kTau * i / 4;
          MeshBuilder one;
          one.quad({-0.16f, 0.08f, 0}, {0.16f, 0.08f, 0}, {0.24f, 0.72f, 0}, {-0.10f, 0.72f, 0}, {140, 146, 146, 255});
          bl.append(one, MatrixRotateZ(a));
        }
        Entity e;
        e.tex = as.metal;
        e.pos = c + Vector3{0, 0, 0.16f};
        e.params.cut = Cut::Wall;
        e.cullRadius = 1.5f;
        // Rotation around Z is not part of Entity: pre-rotate four frames instead.
        static constexpr int kFrames = 6;
        std::vector<Mesh> frames;
        for (int i = 0; i < kFrames; i++) {
          MeshBuilder f;
          f.append(bl, MatrixRotateZ(kTau / 4 * i / kFrames));
          frames.push_back(f.upload());
        }
        e.mesh = frames[0];
        e.update = [frames](Entity& en, float, float t) { en.mesh = frames[(int)(t * 16) % kFrames]; };
        scene.add(e);
      } else if (type == "boiler") {
        m.box({0, 1.3f, 0}, {3.0f, 2.6f, 2.0f}, 2);
        n.cylinder({0, 2.6f, 0}, 0.35f, 0.35f, 2.2f, 8);
        o.boxFit({-0.5f, 0.9f, 1.01f}, {0.9f, 0.7f, 0.05f}, {20, 20, 20, 255}, FaceSouth);
        add(as.machine, Cut::Xray, m, p, 0);
        add(as.pipe, Cut::Wall, n, p, 0);
        add(as.metal, Cut::None, o, p, 0);
        Entity e;
        MeshBuilder f;
        f.quad({-0.4f, -0.28f, 0}, {0.4f, -0.28f, 0}, {0.4f, 0.28f, 0}, {-0.4f, 0.28f, 0}, {128, 128, 128, 255});
        e.mesh = f.upload();
        e.pos = p + Vector3{-0.5f, 0.9f, 1.06f};
        e.params.shade = Shade::Unlit;
        e.cullRadius = 1;
        e.update = [](Entity& en, float, float t) {
          float k = 0.75f + 0.25f * std::sin(t * 9) * std::sin(t * 5.3f);
          en.params.tint = {255, (unsigned char)(140 * k), (unsigned char)(36 * k), 255};
        };
        scene.add(e);
        solid(p, {3.0f, 2.6f, 2.0f});
      } else if (type == "platform") {
        float w = r.opt("w", 4), dd = r.opt("d", 3);
        m.box({0, 0.125f, 0}, {w, 0.25f, dd}, 2, kNeutral, FaceTop);
        n.box({0, 0.125f, 0}, {w, 0.25f, dd}, 1, kNeutral, FaceSides);
        add(as.plate, Cut::None, m, p, 0);
        add(as.hazard, Cut::None, n, p, 0);
        solid(p, {w, 0.25f, dd}, SolidMove | SolidFloor, SurfMetal);
      } else if (type == "steam") {
        steam_.push_back({{r.num(1), r.num(2), r.num(3)}, r.opt("dir", 0) * DEG2RAD});
      } else {
        error = "line " + std::to_string(r.line) + ": unknown prop " + type;
        return false;
      }
    } else if (r.kind != "vent" && r.kind != "passage" && r.kind != "floor") {
      error = "line " + std::to_string(r.line) + ": unknown record " + r.kind;
      return false;
    }
  }

  // ------------------------------------------------------------- light bake
  auto light = [&](Vector3 p, Vector3 n) {
    int cx = std::clamp((int)(p.x + n.x * 0.1f), 0, W - 1), cz = std::clamp((int)(p.z + n.z * 0.1f), 0, D - 1);
    int room = roomOf(cx, cz);
    Vector3 sum = room >= 0 ? styles[room].ambient * 1.35f : Vector3{0.16f, 0.18f, 0.2f};
    sum = sum * (0.8f + 0.2f * n.y);
    Vector3 q = p + n * 0.06f;
    for (const PointLight& l : lights) {
      Vector3 d = l.pos - q;
      float dist = Vector3Length(d);
      if (dist >= l.radius) continue;
      float ndl = Vector3DotProduct(n, d) / dist;
      if (ndl <= 0) continue;
      float a = 1 - dist / l.radius;
      if (!col.clear(q, l.pos, SolidLight)) continue;
      sum = sum + l.color * (a * a * (ndl * 0.85f + 0.15f));
    }
    // Ambient occlusion where floors meet walls.
    if (n.y > 0.5f && p.y < 0.05f) {
      int walls = 0;
      for (float i : {-0.3f, 0.3f})
        for (float j : {-0.3f, 0.3f}) walls += kindAt((int)(p.x + i), (int)(p.z + j)) == Rock;
      sum = sum * (1.0f - 0.13f * walls);
    } else if (std::fabs(n.y) < 0.5f && p.y < 0.3f) sum = sum * 0.72f;
    return Vector3{std::min(sum.x, 2.0f), std::min(sum.y, 2.0f), std::min(sum.z, 2.0f)};
  };
  b.flush(scene, light);

  nav.build(col, 0.5f, 0.30f, 1.75f);

  {
    MeshBuilder m;
    m.boxFit({0, 0.2f, 0}, {0.5f, 0.4f, 0.5f}, kNeutral, FaceAll & ~FaceBottom);
    beltItem_ = m.upload();
  }

  // ------------------------------------------------------------- radar plan
  {
    const int S = kRadarScale;
    Canvas c(W * S, D * S, {0, 0, 0, 0});
    Color floorC{18, 74, 56, 170}, edge{122, 224, 168, 255}, prop{64, 138, 102, 255}, deck{34, 104, 96, 200};
    for (int z = 0; z < D; z++)
      for (int x = 0; x < W; x++) {
        Kind k = kindAt(x, z);
        if (k == Rock) continue;
        for (int j = 0; j < S; j++)
          for (int i = 0; i < S; i++) c.at(x * S + i, z * S + j) = k == Passage ? deck : k == Vent ? ((i + j) & 1 ? floorC : Color{0, 0, 0, 0}) : floorC;
      }
    for (const LevelRecord& r : file.records) {
      if (r.kind == "catwalk" || r.kind == "ramp")
        fill(r, 0, [&](int x, int z) { for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) c.at(x * S + i, z * S + j) = deck; });
    }
    for (int z = 0; z < D * S; z++)
      for (int x = 0; x < W * S; x++) {
        Vector3 p{(x + 0.5f) / S, 0.6f, (z + 0.5f) / S};
        if (kindAt(x / S, z / S) == Open && col.blocked(p, 0.02f, 0.5f, SolidLight)) c.at(x, z) = prop;
      }
    for (int z = 0; z < D * S; z++)
      for (int x = 0; x < W * S; x++) {
        auto rock = [&](int i, int j) { return i < 0 || j < 0 || i >= W * S || j >= D * S || kindAt(i / S, j / S) == Rock; };
        if (rock(x, z) && (!rock(x + 1, z) || !rock(x - 1, z) || !rock(x, z + 1) || !rock(x, z - 1))) c.at(x, z) = edge;
      }
    radar = c.upload(false);
  }
  resetDynamic();
  return true;
}

void World::resetDynamic() {
  for (Door& d : doors) {
    d.open = 0;
    d.hold = 0;
    col.setEnabled(d.solid, true);
  }
  for (const LevelRecord& r : file.records)
    if (r.kind == "door")
      for (Door& d : doors)
        if (d.name == r.str(0)) d.locked = r.opt("lock", 0) > 0;
  events.clear();
}

void World::update(float dt, const std::vector<Presence>& actors) {
  time_ += dt;
  for (Door& d : doors) {
    bool want = false;
    for (const Presence& a : actors)
      if (a.pos.y < 1.5f && distXZ(a.pos, d.pos) < 1.9f && (!d.locked || a.opensLocked)) want = true;
    if (want) {
      if (d.open <= 0) events.push_back({WorldEvent::DoorMove, d.pos});
      d.hold = 0.9f;
    } else d.hold -= dt;
    float before = d.open;
    d.open = approach(d.open, d.hold > 0 ? 1.0f : 0.0f, dt * 3.2f);
    if (before >= 1 && d.open < 1) events.push_back({WorldEvent::DoorMove, d.pos});
    col.setEnabled(d.solid, d.open < 0.55f);
    for (int s = 0; s < 2; s++) {
      float off = (s ? 1 : -1) * (d.width * 0.25f + d.open * d.width * 0.47f);
      d.leaf[s]->pos = d.alongX ? Vector3{d.pos.x + off, 0, d.pos.z} : Vector3{d.pos.x, 0, d.pos.z + off};
    }
  }
  for (Press& p : presses) {
    float t = std::fmod(time_ * 0.42f + p.phase, 1.0f), before = p.head;
    p.head = t < 0.08f ? t / 0.08f : t < 0.2f ? 1.0f : t < 0.7f ? 1 - (t - 0.2f) / 0.5f : 0.0f;
    if (p.head >= 1 && before < 1) events.push_back({WorldEvent::PressSlam, p.pos});
    p.ram->pos.y = 1.62f - p.head * 0.66f;
  }
  scene.update(dt);
}

void World::draw(Renderer& r, const Camera3D& cam, float time) {
  scene.draw(r, cam, 34.0f);

  for (const Belt& b : belts_) {
    int n = (int)((b.x1 - b.x0) / 2.1f);
    for (int i = 0; i < n; i++) {
      float len = b.x1 - b.x0, t = std::fmod(i * 2.1f + time_ * 0.8f, len);
      Vector3 p{b.dir > 0 ? b.x0 + t : b.x1 - t, 0.93f, b.z};
      if (distXZ(p, cam.target) > 16) continue;
      r.lightObject(p);
      DrawParams dp;
      r.draw(beltItem_, i % 3 ? a_->crate : a_->cardboard, MatrixMultiply(MatrixRotateY(i * 0.37f), MatrixTranslate(p.x, p.y, p.z)), dp);
    }
  }
  bool low = cam.position.y < 3.3f;
  for (const Vector3& l : lamps_) {
    if (Vector3Distance(l, cam.target) > 15 || (low && l.y > cam.position.y + 6)) continue;
    if (low) r.sprite(a_->glow, l, {1.3f, 0.9f}, {200, 210, 190, 90}, Blend::Additive);
  }
  for (const Steam& s : steam_) {
    Vector3 d = yawDir(s.yaw);
    for (int i = 0; i < 9; i++) {
      float t = std::fmod(time * 0.9f + i / 9.0f, 1.0f);
      float burst = 0.55f + 0.45f * std::sin(time * 1.1f + s.pos.z);
      Vector3 p = s.pos + d * (t * 1.7f) + Vector3{0, t * t * 1.2f + 0.05f * std::sin(i * 9.0f), std::sin(i * 5.0f) * 0.15f * t};
      r.sprite(a_->smoke, p, {0.25f + t * 1.1f, 0.25f + t * 1.1f}, {190, 196, 196, (unsigned char)(150 * (1 - t) * burst)}, Blend::Alpha);
    }
  }
  for (const Door& d : doors) {
    if (!d.locked || distXZ(d.pos, cam.target) > 14) continue;
    float k = 0.6f + 0.4f * std::sin(time * 4);
    r.sprite(a_->glow, d.pos + Vector3{1.35f, 1.5f, 1.05f}, {0.5f, 0.5f}, {255, 60, 40, (unsigned char)(200 * k)}, Blend::Additive);
  }
}

void World::unload() {
  for (Texture2D t : ownTex_) UnloadTexture(t);
  ownTex_.clear();
  if (radar.id) UnloadTexture(radar);
  // Meshes die with the GL context; the game loads the level once per run.
}
