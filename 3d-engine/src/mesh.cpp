#include "engine/engine.hpp"

#include <algorithm>

namespace eng {

void mbClear(MeshBuilder& b) {
  b.positions.clear();
  b.normals.clear();
  b.uvs.clear();
  b.colors.clear();
  b.indices.clear();
}

static void pushVert(MeshBuilder& b, Vector3 p, Vector3 n, float u, float v, Color c) {
  b.positions.push_back(p.x);
  b.positions.push_back(p.y);
  b.positions.push_back(p.z);
  b.normals.push_back(n.x);
  b.normals.push_back(n.y);
  b.normals.push_back(n.z);
  b.uvs.push_back(u);
  b.uvs.push_back(v);
  b.colors.push_back(c.r);
  b.colors.push_back(c.g);
  b.colors.push_back(c.b);
  b.colors.push_back(c.a);
}

void mbFace(MeshBuilder& b, const Vector3 verts[4], Vector3 normal, Color color, float uScale) {
  unsigned short base = (unsigned short)(b.positions.size() / 3);
  pushVert(b, verts[0], normal, 0, 0, color);
  pushVert(b, verts[1], normal, uScale, 0, color);
  pushVert(b, verts[2], normal, uScale, uScale, color);
  pushVert(b, verts[3], normal, 0, uScale, color);
  b.indices.push_back(base);
  b.indices.push_back(base + 1);
  b.indices.push_back(base + 2);
  b.indices.push_back(base);
  b.indices.push_back(base + 2);
  b.indices.push_back(base + 3);
}

void mbTri(MeshBuilder& b, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 normal, Color color) {
  unsigned short base = (unsigned short)(b.positions.size() / 3);
  pushVert(b, p0, normal, 0, 0, color);
  pushVert(b, p1, normal, 1, 0, color);
  pushVert(b, p2, normal, 0.5f, 1, color);
  b.indices.push_back(base);
  b.indices.push_back(base + 1);
  b.indices.push_back(base + 2);
}

void mbBox(MeshBuilder& b, Vector3 center, Vector3 size, Color color, float uvScale) {
  float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
  float x = center.x, y = center.y, z = center.z;
  Vector3 f0[4] = {{x - hx, y - hy, z + hz}, {x + hx, y - hy, z + hz}, {x + hx, y + hy, z + hz}, {x - hx, y + hy, z + hz}};
  Vector3 f1[4] = {{x + hx, y - hy, z - hz}, {x - hx, y - hy, z - hz}, {x - hx, y + hy, z - hz}, {x + hx, y + hy, z - hz}};
  Vector3 f2[4] = {{x - hx, y - hy, z - hz}, {x - hx, y - hy, z + hz}, {x - hx, y + hy, z + hz}, {x - hx, y + hy, z - hz}};
  Vector3 f3[4] = {{x + hx, y - hy, z + hz}, {x + hx, y - hy, z - hz}, {x + hx, y + hy, z - hz}, {x + hx, y + hy, z + hz}};
  Vector3 f4[4] = {{x - hx, y + hy, z + hz}, {x + hx, y + hy, z + hz}, {x + hx, y + hy, z - hz}, {x - hx, y + hy, z - hz}};
  Vector3 f5[4] = {{x - hx, y - hy, z - hz}, {x + hx, y - hy, z - hz}, {x + hx, y - hy, z + hz}, {x - hx, y - hy, z + hz}};
  mbFace(b, f0, {0, 0, 1}, color, uvScale);
  mbFace(b, f1, {0, 0, -1}, color, uvScale);
  mbFace(b, f2, {-1, 0, 0}, color, uvScale);
  mbFace(b, f3, {1, 0, 0}, color, uvScale);
  mbFace(b, f4, {0, 1, 0}, color, uvScale);
  mbFace(b, f5, {0, -1, 0}, color, uvScale);
}

void mbPlane(MeshBuilder& b, Vector3 center, float w, float d, Color color, float uvScale) {
  float hx = w * 0.5f, hz = d * 0.5f;
  Vector3 f[4] = {{center.x - hx, center.y, center.z + hz},
                  {center.x + hx, center.y, center.z + hz},
                  {center.x + hx, center.y, center.z - hz},
                  {center.x - hx, center.y, center.z - hz}};
  mbFace(b, f, {0, 1, 0}, color, uvScale);
}

void mbCylinder(MeshBuilder& b, Vector3 center, float radius, float height, int segs, Color color) {
  float hy = height * 0.5f;
  for (int i = 0; i < segs; i++) {
    float a0 = (float)i / segs * TAU_F;
    float a1 = (float)(i + 1) / segs * TAU_F;
    Vector3 p0{center.x + std::cos(a0) * radius, center.y - hy, center.z + std::sin(a0) * radius};
    Vector3 p1{center.x + std::cos(a1) * radius, center.y - hy, center.z + std::sin(a1) * radius};
    Vector3 p2{center.x + std::cos(a1) * radius, center.y + hy, center.z + std::sin(a1) * radius};
    Vector3 p3{center.x + std::cos(a0) * radius, center.y + hy, center.z + std::sin(a0) * radius};
    Vector3 n{std::cos((a0 + a1) * 0.5f), 0, std::sin((a0 + a1) * 0.5f)};
    Vector3 face[4] = {p0, p1, p2, p3};
    mbFace(b, face, n, color, 1.0f);
    mbTri(b, {center.x, center.y + hy, center.z}, p3, p2, {0, 1, 0}, color);
    mbTri(b, {center.x, center.y - hy, center.z}, p1, p0, {0, -1, 0}, color);
  }
}

void mbCone(MeshBuilder& b, Vector3 base, float radius, float height, int segs, Color color) {
  Vector3 top{base.x, base.y + height, base.z};
  for (int i = 0; i < segs; i++) {
    float a0 = (float)i / segs * TAU_F;
    float a1 = (float)(i + 1) / segs * TAU_F;
    Vector3 p0{base.x + std::cos(a0) * radius, base.y, base.z + std::sin(a0) * radius};
    Vector3 p1{base.x + std::cos(a1) * radius, base.y, base.z + std::sin(a1) * radius};
    mbTri(b, top, p0, p1, {0, 0.4f, 0}, color);
  }
}

Mesh mbUpload(MeshBuilder& b) {
  Mesh mesh{};
  mesh.vertexCount = (int)(b.positions.size() / 3);
  mesh.triangleCount = (int)(b.indices.size() / 3);
  mesh.vertices = (float*)MemAlloc(mesh.vertexCount * 3 * sizeof(float));
  mesh.normals = (float*)MemAlloc(mesh.vertexCount * 3 * sizeof(float));
  mesh.texcoords = (float*)MemAlloc(mesh.vertexCount * 2 * sizeof(float));
  mesh.colors = (unsigned char*)MemAlloc(mesh.vertexCount * 4);
  mesh.indices = (unsigned short*)MemAlloc(b.indices.size() * sizeof(unsigned short));
  std::copy(b.positions.begin(), b.positions.end(), mesh.vertices);
  std::copy(b.normals.begin(), b.normals.end(), mesh.normals);
  std::copy(b.uvs.begin(), b.uvs.end(), mesh.texcoords);
  std::copy(b.colors.begin(), b.colors.end(), mesh.colors);
  std::copy(b.indices.begin(), b.indices.end(), mesh.indices);
  UploadMesh(&mesh, false);
  return mesh;
}

Mesh makeBox(float w, float h, float d, Color color, float uvScale) {
  MeshBuilder b;
  mbBox(b, {0, 0, 0}, {w, h, d}, color, uvScale);
  return mbUpload(b);
}

Mesh makePlane(float w, float d, Color color, float uvScale) {
  MeshBuilder b;
  mbPlane(b, {0, 0, 0}, w, d, color, uvScale);
  return mbUpload(b);
}

Mesh makeCylinder(float radius, float height, int segs, Color color) {
  MeshBuilder b;
  mbCylinder(b, {0, 0, 0}, radius, height, segs, color);
  return mbUpload(b);
}

Mesh makeMarker() {
  MeshBuilder b;
  mbBox(b, {0, 0.28f, 0}, {0.08f, 0.36f, 0.08f}, Color{255, 220, 80, 255});
  mbBox(b, {0, 0.04f, 0}, {0.08f, 0.08f, 0.08f}, Color{255, 220, 80, 255});
  return mbUpload(b);
}

}  // namespace eng
