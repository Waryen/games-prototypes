// Procedural geometry. Everything is unindexed triangles with per-vertex colour,
// so lighting can be baked in the vertices (Gouraud), the way PSX games did it.
#pragma once

#include <functional>
#include <vector>

#include "eng/math.hpp"

namespace eng {

struct Vertex {
  Vector3 pos;
  Vector3 normal;
  Vector2 uv;
  Color color;  // 128 = neutral (PSX convention), above brightens
};

constexpr Color kNeutral{128, 128, 128, 255};

// Maps a texture region: final uv = offset + uv * scale.
struct UvRect {
  float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
};

// One cross-section of a lofted body (limbs, torso, head...).
struct Ring {
  float y;
  float cx, cz;
  float rx, rz;
};

enum BoxFaces : int {
  FaceTop = 1,
  FaceBottom = 2,
  FaceNorth = 4,  // -Z
  FaceSouth = 8,  // +Z
  FaceEast = 16,  // +X
  FaceWest = 32,  // -X
  FaceSides = 60,
  FaceAll = 63
};

class MeshBuilder {
 public:
  std::vector<Vertex> verts;

  void tri(const Vertex& a, const Vertex& b, const Vertex& c);
  // Counter-clockwise quad; the normal is derived from the winding.
  void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color = kNeutral, UvRect uv = {});
  // origin + du + dv parallelogram split in cells of at most maxCell metres, tiled texture.
  void patch(Vector3 origin, Vector3 du, Vector3 dv, float maxCell, float metresPerTile, Color color = kNeutral,
             Vector2 uvOrigin = {0, 0});
  void box(Vector3 center, Vector3 size, float metresPerTile = 1.0f, Color color = kNeutral, int faces = FaceAll,
           float maxCell = 1.5f);
  // Box with the full texture stretched on each face.
  void boxFit(Vector3 center, Vector3 size, Color color = kNeutral, int faces = FaceAll, UvRect uv = {});
  void cylinder(Vector3 base, float r0, float r1, float height, int segs, Color color = kNeutral, bool capTop = true,
                float uTiles = 2.0f, float vTiles = 1.0f);
  // Horizontal or oblique tube between two points.
  void tube(Vector3 a, Vector3 b, float radius, int segs, Color color = kNeutral);
  void loft(const std::vector<Ring>& rings, int segs, UvRect uv, Color color = kNeutral, bool capEnds = true);
  void append(const MeshBuilder& other, Matrix xform);

  // Multiplies vertex colours by light(position, normal).
  void bake(const std::function<Vector3(Vector3, Vector3)>& light);

  bool empty() const { return verts.empty(); }
  Mesh upload() const;
};

}  // namespace eng
