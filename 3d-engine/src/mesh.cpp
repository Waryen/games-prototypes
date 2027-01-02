#include "eng/mesh.hpp"

#include <algorithm>

namespace eng {

void MeshBuilder::tri(const Vertex& a, const Vertex& b, const Vertex& c) {
  verts.push_back(a);
  verts.push_back(b);
  verts.push_back(c);
}

void MeshBuilder::quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, UvRect uv) {
  Vector3 n = Vector3Normalize(Vector3CrossProduct(b - a, c - a));
  Vertex va{a, n, {uv.u0, uv.v1}, color};
  Vertex vb{b, n, {uv.u1, uv.v1}, color};
  Vertex vc{c, n, {uv.u1, uv.v0}, color};
  Vertex vd{d, n, {uv.u0, uv.v0}, color};
  tri(va, vb, vc);
  tri(va, vc, vd);
}

void MeshBuilder::patch(Vector3 o, Vector3 du, Vector3 dv, float maxCell, float mpt, Color color, Vector2 uvo) {
  float lu = Vector3Length(du), lv = Vector3Length(dv);
  int nu = std::max(1, (int)std::ceil(lu / maxCell - 0.01f));
  int nv = std::max(1, (int)std::ceil(lv / maxCell - 0.01f));
  Vector3 n = Vector3Normalize(Vector3CrossProduct(du, dv));
  auto at = [&](int i, int j) {
    float fu = (float)i / nu, fv = (float)j / nv;
    return Vertex{o + du * fu + dv * fv, n, {uvo.x + fu * lu / mpt, uvo.y - fv * lv / mpt}, color};
  };
  for (int j = 0; j < nv; j++)
    for (int i = 0; i < nu; i++) {
      Vertex a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
      // Alternate the diagonal so baked light does not show a constant bias.
      if ((i + j) & 1) {
        tri(a, b, d);
        tri(b, c, d);
      } else {
        tri(a, b, c);
        tri(a, c, d);
      }
    }
}

void MeshBuilder::box(Vector3 c, Vector3 s, float mpt, Color color, int faces, float maxCell) {
  Vector3 a = c - s * 0.5f, b = c + s * 0.5f;
  Vector3 X{s.x, 0, 0}, Y{0, s.y, 0}, Z{0, 0, s.z};
  if (faces & FaceTop) patch({a.x, b.y, b.z}, X, Z * -1.0f, maxCell, mpt, color);
  if (faces & FaceBottom) patch({a.x, a.y, a.z}, X, Z, maxCell, mpt, color);
  if (faces & FaceSouth) patch({a.x, a.y, b.z}, X, Y, maxCell, mpt, color);
  if (faces & FaceNorth) patch({b.x, a.y, a.z}, X * -1.0f, Y, maxCell, mpt, color);
  if (faces & FaceEast) patch({b.x, a.y, b.z}, Z * -1.0f, Y, maxCell, mpt, color);
  if (faces & FaceWest) patch({a.x, a.y, a.z}, Z, Y, maxCell, mpt, color);
}

void MeshBuilder::boxFit(Vector3 c, Vector3 s, Color col, int faces, UvRect uv) {
  Vector3 a = c - s * 0.5f, b = c + s * 0.5f;
  if (faces & FaceTop) quad({a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, col, uv);
  if (faces & FaceBottom) quad({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, col, uv);
  if (faces & FaceSouth) quad({a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, col, uv);
  if (faces & FaceNorth) quad({b.x, a.y, a.z}, {a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, col, uv);
  if (faces & FaceEast) quad({b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, col, uv);
  if (faces & FaceWest) quad({a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, col, uv);
}

void MeshBuilder::cylinder(Vector3 p, float r0, float r1, float h, int segs, Color col, bool cap, float ut, float vt) {
  for (int i = 0; i < segs; i++) {
    float a0 = kTau * i / segs, a1 = kTau * (i + 1) / segs;
    Vector3 d0{std::sin(a0), 0, std::cos(a0)}, d1{std::sin(a1), 0, std::cos(a1)};
    float u0 = ut * i / segs, u1 = ut * (i + 1) / segs;
    Vertex a{p + d0 * r0, d0, {u0, vt}, col}, b{p + d1 * r0, d1, {u1, vt}, col};
    Vertex c{p + d1 * r1 + Vector3{0, h, 0}, d1, {u1, 0}, col}, d{p + d0 * r1 + Vector3{0, h, 0}, d0, {u0, 0}, col};
    tri(a, b, c);
    tri(a, c, d);
    if (cap && r1 > 0.001f) {
      Vector3 up{0, 1, 0};
      Vertex m{p + Vector3{0, h, 0}, up, {0.5f, 0.5f}, col};
      Vertex e = d, f = c;
      e.normal = f.normal = up;
      e.uv = {0.5f + d0.x * 0.5f, 0.5f + d0.z * 0.5f};
      f.uv = {0.5f + d1.x * 0.5f, 0.5f + d1.z * 0.5f};
      tri(m, e, f);
    }
  }
}

void MeshBuilder::tube(Vector3 a, Vector3 b, float r, int segs, Color col) {
  Vector3 axis = Vector3Normalize(b - a);
  Vector3 ref = std::fabs(axis.y) > 0.9f ? Vector3{1, 0, 0} : Vector3{0, 1, 0};
  Vector3 s = Vector3Normalize(Vector3CrossProduct(ref, axis));
  Vector3 t = Vector3CrossProduct(axis, s);
  float len = Vector3Length(b - a);
  int n = std::max(1, (int)std::ceil(len / 2.0f));
  for (int k = 0; k < n; k++) {
    Vector3 p0 = mix3(a, b, (float)k / n), p1 = mix3(a, b, (float)(k + 1) / n);
    float v0 = len * k / n, v1 = len * (k + 1) / n;
    for (int i = 0; i < segs; i++) {
      float a0 = kTau * i / segs, a1 = kTau * (i + 1) / segs;
      Vector3 d0 = s * std::cos(a0) + t * std::sin(a0), d1 = s * std::cos(a1) + t * std::sin(a1);
      float u0 = (float)i / segs, u1 = (float)(i + 1) / segs;
      Vertex va{p0 + d0 * r, d0, {u0, v0}, col}, vb{p0 + d1 * r, d1, {u1, v0}, col};
      Vertex vc{p1 + d1 * r, d1, {u1, v1}, col}, vd{p1 + d0 * r, d0, {u0, v1}, col};
      tri(va, vb, vc);
      tri(va, vc, vd);
    }
  }
}

void MeshBuilder::loft(const std::vector<Ring>& rings, int segs, UvRect uv, Color col, bool capEnds) {
  // Angle 0 faces -Z so that the centre of the texture region lands on the front (+Z).
  auto dir = [&](int i) {
    float a = kTau * i / segs + kPi;
    return Vector2{std::sin(a), std::cos(a)};
  };
  float y0 = rings.front().y, y1 = rings.back().y;
  auto at = [&](const Ring& r, int i) {
    Vector2 d = dir(i);
    Vector3 n = Vector3Normalize({d.x / std::fmax(r.rx, 0.01f), 0, d.y / std::fmax(r.rz, 0.01f)});
    float u = mixf(uv.u0, uv.u1, (float)i / segs);
    float v = mixf(uv.v1, uv.v0, (r.y - y0) / (y1 - y0));
    return Vertex{{r.cx + d.x * r.rx, r.y, r.cz + d.y * r.rz}, n, {u, v}, col};
  };
  bool up = y1 > y0;
  for (size_t k = 0; k + 1 < rings.size(); k++)
    for (int i = 0; i < segs; i++) {
      Vertex a = at(rings[k], i), b = at(rings[k], i + 1), c = at(rings[k + 1], i + 1), d = at(rings[k + 1], i);
      if (up) {
        tri(a, b, c);
        tri(a, c, d);
      } else {
        tri(a, c, b);
        tri(a, d, c);
      }
    }
  if (!capEnds) return;
  for (int e = 0; e < 2; e++) {
    const Ring& r = e ? rings.back() : rings.front();
    bool top = (e == 1) == up;
    Vector3 n{0, top ? 1.0f : -1.0f, 0};
    Vertex m = at(r, 0);
    m.pos = {r.cx, r.y, r.cz};
    m.normal = n;
    m.uv.x = (uv.u0 + uv.u1) * 0.5f;
    for (int i = 0; i < segs; i++) {
      Vertex a = at(r, i), b = at(r, i + 1);
      a.normal = b.normal = n;
      if (top) tri(m, a, b);
      else tri(m, b, a);
    }
  }
}

void MeshBuilder::append(const MeshBuilder& o, Matrix x) {
  Matrix rot = x;
  rot.m12 = rot.m13 = rot.m14 = 0;
  for (Vertex v : o.verts) {
    v.pos = Vector3Transform(v.pos, x);
    v.normal = Vector3Normalize(Vector3Transform(v.normal, rot));
    verts.push_back(v);
  }
}

void MeshBuilder::bake(const std::function<Vector3(Vector3, Vector3)>& light) {
  for (Vertex& v : verts) {
    Vector3 l = light(v.pos, v.normal);
    v.color.r = (unsigned char)clampf(v.color.r * l.x, 0, 255);
    v.color.g = (unsigned char)clampf(v.color.g * l.y, 0, 255);
    v.color.b = (unsigned char)clampf(v.color.b * l.z, 0, 255);
  }
}

Mesh MeshBuilder::upload() const {
  Mesh m{};
  m.vertexCount = (int)verts.size();
  m.triangleCount = m.vertexCount / 3;
  if (!m.vertexCount) return m;
  m.vertices = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
  m.normals = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
  m.texcoords = (float*)MemAlloc(m.vertexCount * 2 * sizeof(float));
  m.colors = (unsigned char*)MemAlloc(m.vertexCount * 4);
  for (int i = 0; i < m.vertexCount; i++) {
    const Vertex& v = verts[i];
    m.vertices[i * 3] = v.pos.x;
    m.vertices[i * 3 + 1] = v.pos.y;
    m.vertices[i * 3 + 2] = v.pos.z;
    m.normals[i * 3] = v.normal.x;
    m.normals[i * 3 + 1] = v.normal.y;
    m.normals[i * 3 + 2] = v.normal.z;
    m.texcoords[i * 2] = v.uv.x;
    m.texcoords[i * 2 + 1] = v.uv.y;
    m.colors[i * 4] = v.color.r;
    m.colors[i * 4 + 1] = v.color.g;
    m.colors[i * 4 + 2] = v.color.b;
    m.colors[i * 4 + 3] = v.color.a;
  }
  UploadMesh(&m, false);
  return m;
}

}  // namespace eng
