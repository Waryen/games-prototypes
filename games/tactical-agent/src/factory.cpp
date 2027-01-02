#include "factory.hpp"

#include <cmath>
#include <cstring>

using eng::AABB;
using eng::aabbFromCenter;

Vector3 cellCenter(int c, int r) {
  return Vector3{c * FactoryLevel::CELL + FactoryLevel::CELL * 0.5f, 0,
                 r * FactoryLevel::CELL + FactoryLevel::CELL * 0.5f};
}

char FactoryLevel::at(int c, int r) const {
  if (r < 0 || c < 0 || r >= rows || c >= cols) return '#';
  return map[r][c];
}

bool FactoryLevel::isMetal(float x, float z) const {
  int c = (int)std::floor(x / CELL);
  int r = (int)std::floor(z / CELL);
  char ch = at(c, r);
  return ch == 'G' || ch == '=' || ch == '~';
}

bool FactoryLevel::inCrawl(float x, float z) const {
  for (const AABB& zbox : crawlZones) {
    if (x >= zbox.min.x && x <= zbox.max.x && z >= zbox.min.z && z <= zbox.max.z) return true;
  }
  return false;
}

// Factory floor plan. Two routes to the bomb:
//  - east warehouse / catwalk / south bay
//  - west service corridor and crawl vents
//
// # wall   . floor   S spawn   B bomb   C crate   M machine   T tank
// D door   = catwalk G grate   ~ conveyor   V vent/crawl   A ammo   R ration
// U suppressor   H stair
static const char* MAP[] = {
    "################################",
    "#......#............#..........#",
    "#..S...#...CC.......#..........#",
    "#......#............#...####...#",
    "#..A...D............D...#..#...#",
    "#......#............#...#..#...#",
    "####D###............#...####...#",
    "#......#............#..........#",
    "#..MM..#...======...#..........#",
    "#......#...=....=...#....TT....#",
    "#..R...D...H....H...D..........#",
    "#......#...======...#..........#",
    "#.VVVV.#............#...CCC....#",
    "#......#............#..........#",
    "#.GGGG.#....~~~~....#..........#",
    "########............############",
    "#..................#...........#",
    "#..................D...........#",
    "#......U...........#........B..#",
    "#..................#...........#",
    "################################",
};

FactoryLevel buildFactory() {
  FactoryLevel lv;
  lv.rows = (int)(sizeof(MAP) / sizeof(MAP[0]));
  lv.cols = (int)std::strlen(MAP[0]);
  lv.map.assign(MAP, MAP + lv.rows);
  lv.width = lv.cols * FactoryLevel::CELL;
  lv.depth = lv.rows * FactoryLevel::CELL;
  lv.spawn = cellCenter(3, 2);
  lv.bomb = cellCenter(28, 18);

  auto addSolid = [&](AABB box, bool los) {
    lv.solids.push_back(box);
    if (los) lv.losBlockers.push_back(box);
  };

  // Merge wall rectangles for fewer AABBs.
  std::vector<char> used(lv.rows * lv.cols, 0);
  for (int r = 0; r < lv.rows; r++) {
    for (int c = 0; c < lv.cols; c++) {
      if (lv.map[r][c] != '#' || used[r * lv.cols + c]) continue;
      int w = 1;
      while (c + w < lv.cols && lv.map[r][c + w] == '#' && !used[r * lv.cols + c + w]) w++;
      int h = 1;
      bool grow = true;
      while (r + h < lv.rows && grow) {
        for (int k = 0; k < w; k++) {
          if (lv.map[r + h][c + k] != '#' || used[(r + h) * lv.cols + c + k]) {
            grow = false;
            break;
          }
        }
        if (grow) h++;
      }
      for (int rr = r; rr < r + h; rr++)
        for (int cc = c; cc < c + w; cc++) used[rr * lv.cols + cc] = 1;
      float x = (c + w * 0.5f) * FactoryLevel::CELL;
      float z = (r + h * 0.5f) * FactoryLevel::CELL;
      AABB box = aabbFromCenter(x, 1.4f, z, w * FactoryLevel::CELL, 2.8f, h * FactoryLevel::CELL);
      lv.walls.push_back(box);
      addSolid(box, true);
    }
  }

  for (int r = 0; r < lv.rows; r++) {
    for (int c = 0; c < lv.cols; c++) {
      char ch = lv.map[r][c];
      Vector3 p = cellCenter(c, r);
      if (ch == 'S') lv.spawn = p;
      if (ch == 'B') lv.bomb = p;
      if (ch == 'C') {
        lv.crates.push_back(p);
        addSolid(aabbFromCenter(p.x, 0.58f, p.z, 1.25f, 1.16f, 1.25f), true);
      }
      if (ch == 'M') {
        lv.machines.push_back(p);
        addSolid(aabbFromCenter(p.x, 0.95f, p.z, 1.55f, 1.9f, 1.55f), true);
      }
      if (ch == 'T') {
        lv.tanks.push_back(p);
        addSolid(aabbFromCenter(p.x, 1.15f, p.z, 1.4f, 2.3f, 1.4f), true);
      }
      if (ch == '=') {
        lv.catwalks.push_back(p);
        AABB deck = aabbFromCenter(p.x, 2.35f, p.z, FactoryLevel::CELL, 0.18f, FactoryLevel::CELL);
        lv.platforms.push_back(deck);
        lv.rails.push_back(p);
      }
      if (ch == 'H') {
        lv.stairs.push_back(p);
        // Stepped platforms climbing toward +Z or nearby catwalk.
        for (int i = 0; i < 5; i++) {
          float y = 0.28f + i * 0.42f;
          float z = p.z - 0.8f + i * 0.38f;
          lv.platforms.push_back(aabbFromCenter(p.x, y, z, 1.5f, 0.16f, 0.42f));
        }
      }
      if (ch == 'V') {
        lv.vents.push_back(p);
        AABB crawl = aabbFromCenter(p.x, 0.45f, p.z, FactoryLevel::CELL, 0.9f, FactoryLevel::CELL);
        lv.crawlZones.push_back(crawl);
        lv.ceilings.push_back(aabbFromCenter(p.x, 1.15f, p.z, FactoryLevel::CELL, 0.35f, FactoryLevel::CELL));
      }
      if (ch == '~') lv.conveyors.push_back(p);
      if (ch == 'G') lv.grates.push_back(p);
      if (ch == 'A') lv.pickups.push_back(Pickup{p, 0, false});
      if (ch == 'R') lv.pickups.push_back(Pickup{p, 1, false});
      if (ch == 'U') lv.pickups.push_back(Pickup{p, 2, false});
    }
  }

  // Ground is always a platform at y=0.
  lv.platforms.push_back(aabbFromCenter(lv.width * 0.5f, -0.1f, lv.depth * 0.5f, lv.width, 0.2f, lv.depth));

  lv.nav.build(0, 0, lv.cols * 2, lv.rows * 2, 1.0f, lv.solids, 0.42f);

  auto wp = [&](int c, int r) { return cellCenter(c, r); };
  lv.guards = {
      {"warehouse", wp(12, 3), 3.14159f, {wp(12, 3), wp(12, 6), wp(16, 6), wp(16, 3)}},
      {"crosshall", wp(14, 7), 1.5708f, {wp(8, 7), wp(18, 7), wp(18, 6), wp(8, 6)}},
      {"machine", wp(4, 8), 0, {wp(4, 8), wp(4, 11), wp(6, 11), wp(6, 8)}},
      {"catwalk", wp(14, 8), 0, {wp(12, 8), wp(17, 8), wp(17, 11), wp(12, 11)}},
      {"office", wp(24, 4), 3.14159f, {wp(22, 3), wp(26, 3), wp(26, 5), wp(22, 5)}},
      {"south", wp(10, 16), -1.5708f, {wp(4, 16), wp(16, 16), wp(16, 18), wp(4, 18)}},
      {"bombdoor", wp(18, 17), 1.5708f, {wp(16, 17), wp(20, 17), wp(20, 18), wp(16, 18)}},
      {"bombroom", wp(26, 18), 3.14159f, {wp(24, 17), wp(29, 17), wp(29, 19), wp(24, 19)}},
  };
  // Catwalk guard stands on the deck.
  lv.guards[3].pos.y = 2.44f;
  for (auto& w : lv.guards[3].waypoints) w.y = 2.44f;

  return lv;
}
