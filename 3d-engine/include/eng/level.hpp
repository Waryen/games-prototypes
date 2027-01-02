// Plain-text level format. One record per line:
//
//   kind  arg arg arg ...  key=value key=value     # comment
//
// The engine understands the structural records and keeps the others for the game:
//   size W D                      map size in metres (1 tile = 1 m), everything starts solid
//   room NAME x z w d key=...     carves a named rectangle; options are kept with the room
//   carve x z w d [room=NAME]     carves an anonymous opening (corridor, doorway) attached to a room
#pragma once

#include <map>
#include <string>
#include <vector>

#include "eng/math.hpp"

namespace eng {

struct LevelRecord {
  std::string kind;
  std::vector<std::string> args;
  std::map<std::string, std::string> opts;
  int line = 0;
  float num(size_t i, float def = 0) const;
  std::string str(size_t i, const std::string& def = "") const;
  float opt(const std::string& key, float def) const;
  std::string optStr(const std::string& key, const std::string& def = "") const;
  bool has(const std::string& key) const { return opts.count(key) > 0; }
};

struct RoomInfo {
  std::string name;
  float x = 0, z = 0, w = 0, d = 0;
  LevelRecord rec;
};

struct LevelFile {
  int width = 0, depth = 0;
  std::vector<RoomInfo> rooms;
  std::vector<LevelRecord> records;  // non structural records, in file order
  std::vector<int> cells;            // room index, or -1 for solid rock
  std::string error;                 // empty when the file parsed

  int roomAt(int cx, int cz) const {
    return cx < 0 || cz < 0 || cx >= width || cz >= depth ? -1 : cells[cz * width + cx];
  }
  bool open(int cx, int cz) const { return roomAt(cx, cz) >= 0; }
  int findRoom(const std::string& name) const;
};

LevelFile parseLevel(const std::string& text);

}  // namespace eng
