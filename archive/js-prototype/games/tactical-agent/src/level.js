import { aabbFromCenter } from "../../../3d-engine/src/index.js";

export const CELL = 2;

/**
 * Factory floor plan.
 * # wall  . floor  S spawn  B bomb  C crate  M machine  T tank/pipe
 */
export const MAP = [
  "####################################",
  "#........#.............#...........#",
  "#........#.............#...........#",
  "#...S....#....C...C....#...........#",
  "#........#.............#...........#",
  "#........#......C......#...........#",
  "#........D.............#...........#",
  "#........#.............#...........#",
  "##########.............#...........#",
  "#......................D...........#",
  "#......................#...........#",
  "#....##########........#...........#",
  "#....#M......T#........#...######..#",
  "#....#........#........#...#....#..#",
  "#....#........D........D...#....#..#",
  "#....#........#........#...#....#..#",
  "#....##########........#...###D##..#",
  "#......................#...........#",
  "#......................#...........#",
  "#....C...C.............#...........#",
  "#......................#...........#",
  "#..........#############...........#",
  "#..........#.......................#",
  "#..........#.......................#",
  "#..........D.......................#",
  "#..........#.......................#",
  "#..........#.....C....B............#",
  "#..........#.......................#",
  "####################################",
];

export const GUARD_DEFS = [
  {
    id: "warehouse",
    cell: [16, 3],
    yaw: Math.PI,
    waypoints: [[16, 3], [16, 7], [20, 7], [20, 3]],
  },
  {
    id: "crosshall",
    cell: [18, 10],
    yaw: Math.PI / 2,
    waypoints: [[8, 10], [22, 10], [22, 9], [8, 9]],
  },
  {
    id: "machine",
    cell: [8, 13],
    yaw: 0,
    waypoints: [[8, 13], [8, 15], [11, 15], [11, 13]],
  },
  {
    id: "office",
    cell: [29, 14],
    yaw: Math.PI,
    waypoints: [[29, 13], [29, 15], [31, 15], [31, 13]],
  },
  {
    id: "south",
    cell: [16, 19],
    yaw: -Math.PI / 2,
    waypoints: [[6, 19], [20, 19], [20, 20], [6, 20]],
  },
  {
    id: "bombdoor",
    cell: [16, 24],
    yaw: Math.PI / 2,
    waypoints: [[14, 24], [20, 24], [20, 26], [14, 26]],
  },
  {
    id: "bombroom",
    cell: [26, 26],
    yaw: Math.PI,
    waypoints: [[24, 26], [30, 26], [30, 23], [24, 23]],
  },
];

function cellCenter(col, row) {
  return { x: col * CELL + CELL / 2, z: row * CELL + CELL / 2 };
}

function isWall(map, col, row) {
  if (row < 0 || col < 0 || row >= map.length || col >= map[0].length) return true;
  return map[row][col] === "#";
}

function mergeWalls(map) {
  const rows = map.length;
  const cols = map[0].length;
  const used = Array.from({ length: rows }, () => Array(cols).fill(false));
  const walls = [];
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (map[r][c] !== "#" || used[r][c]) continue;
      let w = 1;
      while (c + w < cols && map[r][c + w] === "#" && !used[r][c + w]) w++;
      let h = 1;
      outer: while (r + h < rows) {
        for (let k = 0; k < w; k++) {
          if (map[r + h][c + k] !== "#" || used[r + h][c + k]) break outer;
        }
        h++;
      }
      for (let rr = r; rr < r + h; rr++) {
        for (let cc = c; cc < c + w; cc++) used[rr][cc] = true;
      }
      const x = (c + w / 2) * CELL;
      const z = (r + h / 2) * CELL;
      walls.push({
        x,
        z,
        w: w * CELL,
        d: h * CELL,
        h: 2.35,
        box: aabbFromCenter(x, z, w * CELL, h * CELL),
      });
    }
  }
  return walls;
}

export function buildLevel() {
  const map = MAP;
  const rows = map.length;
  const cols = map[0].length;
  const walls = mergeWalls(map);
  const crates = [];
  const machines = [];
  let spawn = cellCenter(3, 3);
  let bomb = cellCenter(24, 26);

  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      const ch = map[r][c];
      const p = cellCenter(c, r);
      if (ch === "S") spawn = p;
      if (ch === "B") bomb = p;
      if (ch === "C") {
        crates.push({
          x: p.x,
          z: p.z,
          w: 1.25,
          d: 1.25,
          h: 1.15,
          box: aabbFromCenter(p.x, p.z, 1.25, 1.25),
        });
      }
      if (ch === "M" || ch === "T") {
        machines.push({
          kind: ch === "M" ? "press" : "tank",
          x: p.x,
          z: p.z,
          w: 1.5,
          d: 1.5,
          h: ch === "M" ? 1.8 : 2.2,
          box: aabbFromCenter(p.x, p.z, 1.5, 1.5),
        });
      }
    }
  }

  const blockers = [
    ...walls.map((w) => w.box),
    ...crates.map((c) => c.box),
    ...machines.map((m) => m.box),
  ];

  const guards = GUARD_DEFS.map((g) => {
    const start = cellCenter(g.cell[0], g.cell[1]);
    return {
      ...g,
      x: start.x,
      z: start.z,
      waypoints: g.waypoints.map(([c, r]) => cellCenter(c, r)),
    };
  });

  return {
    map,
    rows,
    cols,
    width: cols * CELL,
    depth: rows * CELL,
    walls,
    crates,
    machines,
    blockers,
    spawn,
    bomb,
    guards,
    isWall: (col, row) => isWall(map, col, row),
    cellCenter,
  };
}

export function findOpenCellNear(level, x, z) {
  return { x, z };
}
