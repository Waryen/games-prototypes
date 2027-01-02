#include "eng/level.hpp"

#include <cstdlib>
#include <sstream>

namespace eng {

float LevelRecord::num(size_t i, float def) const { return i < args.size() ? (float)std::atof(args[i].c_str()) : def; }
std::string LevelRecord::str(size_t i, const std::string& def) const { return i < args.size() ? args[i] : def; }
float LevelRecord::opt(const std::string& k, float def) const {
  auto it = opts.find(k);
  return it == opts.end() ? def : (float)std::atof(it->second.c_str());
}
std::string LevelRecord::optStr(const std::string& k, const std::string& def) const {
  auto it = opts.find(k);
  return it == opts.end() ? def : it->second;
}

int LevelFile::findRoom(const std::string& n) const {
  for (size_t i = 0; i < rooms.size(); i++)
    if (rooms[i].name == n) return (int)i;
  return -1;
}

LevelFile parseLevel(const std::string& text) {
  LevelFile lv;
  std::istringstream in(text);
  std::string line;
  int no = 0;
  auto fail = [&](const std::string& m) {
    if (lv.error.empty()) lv.error = "line " + std::to_string(no) + ": " + m;
  };
  auto carve = [&](int room, int x, int z, int w, int d) {
    if (x < 0 || z < 0 || x + w > lv.width || z + d > lv.depth) return fail("rectangle outside of the map");
    for (int j = z; j < z + d; j++)
      for (int i = x; i < x + w; i++) lv.cells[j * lv.width + i] = room;
  };
  while (std::getline(in, line)) {
    no++;
    size_t hash = line.find('#');
    if (hash != std::string::npos) line.resize(hash);
    std::istringstream ls(line);
    LevelRecord r;
    r.line = no;
    if (!(ls >> r.kind)) continue;
    std::string tok;
    while (ls >> tok) {
      size_t eq = tok.find('=');
      if (eq != std::string::npos) r.opts[tok.substr(0, eq)] = tok.substr(eq + 1);
      else r.args.push_back(tok);
    }
    if (r.kind == "size") {
      lv.width = (int)r.num(0);
      lv.depth = (int)r.num(1);
      lv.cells.assign(lv.width * lv.depth, -1);
    } else if (r.kind == "room") {
      RoomInfo ri{r.str(0), r.num(1), r.num(2), r.num(3), r.num(4), r};
      lv.rooms.push_back(ri);
      carve((int)lv.rooms.size() - 1, (int)ri.x, (int)ri.z, (int)ri.w, (int)ri.d);
    } else if (r.kind == "carve") {
      int room = r.has("room") ? lv.findRoom(r.optStr("room")) : (int)lv.rooms.size() - 1;
      if (room < 0) fail("unknown room " + r.optStr("room"));
      else carve(room, (int)r.num(0), (int)r.num(1), (int)r.num(2), (int)r.num(3));
    } else lv.records.push_back(r);
  }
  if (!lv.width || !lv.depth) fail("missing size");
  return lv;
}

}  // namespace eng
