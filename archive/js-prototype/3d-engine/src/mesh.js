/** Procedural mesh builders. Each mesh is CPU-side until uploaded by the renderer. */

function pushFace(mesh, positions, normals, colors, uvs, indices, verts, normal, color, uvScale = 1) {
  const base = mesh.positions.length / 3;
  for (let i = 0; i < verts.length; i++) {
    const v = verts[i];
    mesh.positions.push(v[0], v[1], v[2]);
    mesh.normals.push(normal[0], normal[1], normal[2]);
    mesh.colors.push(color[0], color[1], color[2]);
    mesh.uvs.push(v[3] * uvScale, v[4] * uvScale);
  }
  indices.push(base, base + 1, base + 2, base, base + 2, base + 3);
}

export function createMeshData() {
  return {
    positions: [],
    normals: [],
    colors: [],
    uvs: [],
    indices: [],
  };
}

export function finalizeMesh(data) {
  const IndexArray = data.positions.length / 3 > 65535 ? Uint32Array : Uint16Array;
  return {
    positions: new Float32Array(data.positions),
    normals: new Float32Array(data.normals),
    colors: new Float32Array(data.colors),
    uvs: new Float32Array(data.uvs),
    indices: new IndexArray(data.indices),
    vertexCount: data.positions.length / 3,
    indexCount: data.indices.length,
  };
}

export function createBox(width, height, depth, color = [1, 1, 1], uvScale = 1) {
  const mesh = createMeshData();
  const hx = width / 2;
  const hy = height / 2;
  const hz = depth / 2;
  const c = color;
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [-hx, -hy, hz, 0, 0], [hx, -hy, hz, 1, 0], [hx, hy, hz, 1, 1], [-hx, hy, hz, 0, 1],
  ], [0, 0, 1], c, uvScale);
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [hx, -hy, -hz, 0, 0], [-hx, -hy, -hz, 1, 0], [-hx, hy, -hz, 1, 1], [hx, hy, -hz, 0, 1],
  ], [0, 0, -1], c, uvScale);
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [-hx, -hy, -hz, 0, 0], [-hx, -hy, hz, 1, 0], [-hx, hy, hz, 1, 1], [-hx, hy, -hz, 0, 1],
  ], [-1, 0, 0], c, uvScale);
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [hx, -hy, hz, 0, 0], [hx, -hy, -hz, 1, 0], [hx, hy, -hz, 1, 1], [hx, hy, hz, 0, 1],
  ], [1, 0, 0], c, uvScale);
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [-hx, hy, hz, 0, 0], [hx, hy, hz, 1, 0], [hx, hy, -hz, 1, 1], [-hx, hy, -hz, 0, 1],
  ], [0, 1, 0], c, uvScale);
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [-hx, -hy, -hz, 0, 0], [hx, -hy, -hz, 1, 0], [hx, -hy, hz, 1, 1], [-hx, -hy, hz, 0, 1],
  ], [0, -1, 0], c, uvScale);
  return finalizeMesh(mesh);
}

export function createPlane(width, depth, color = [1, 1, 1], uvScale = 1) {
  const mesh = createMeshData();
  const hx = width / 2;
  const hz = depth / 2;
  pushFace(mesh, 0, 0, 0, 0, mesh.indices, [
    [-hx, 0, hz, 0, 0], [hx, 0, hz, 1, 0], [hx, 0, -hz, 1, 1], [-hx, 0, -hz, 0, 1],
  ], [0, 1, 0], color, uvScale);
  return finalizeMesh(mesh);
}

export function createCylinder(radius, height, segments = 8, color = [1, 1, 1]) {
  const mesh = createMeshData();
  const hy = height / 2;
  for (let i = 0; i < segments; i++) {
    const a0 = (i / segments) * Math.PI * 2;
    const a1 = ((i + 1) / segments) * Math.PI * 2;
    const x0 = Math.cos(a0) * radius;
    const z0 = Math.sin(a0) * radius;
    const x1 = Math.cos(a1) * radius;
    const z1 = Math.sin(a1) * radius;
    const nx = Math.cos((a0 + a1) / 2);
    const nz = Math.sin((a0 + a1) / 2);
    const base = mesh.positions.length / 3;
    mesh.positions.push(x0, -hy, z0, x1, -hy, z1, x1, hy, z1, x0, hy, z0);
    for (let k = 0; k < 4; k++) {
      mesh.normals.push(nx, 0, nz);
      mesh.colors.push(color[0], color[1], color[2]);
    }
    mesh.uvs.push(i / segments, 0, (i + 1) / segments, 0, (i + 1) / segments, 1, i / segments, 1);
    mesh.indices.push(base, base + 1, base + 2, base, base + 2, base + 3);

    const top = mesh.positions.length / 3;
    mesh.positions.push(0, hy, 0, x0, hy, z0, x1, hy, z1);
    for (let k = 0; k < 3; k++) {
      mesh.normals.push(0, 1, 0);
      mesh.colors.push(color[0] * 1.05, color[1] * 1.05, color[2] * 1.05);
      mesh.uvs.push(0.5, 0.5);
    }
    mesh.indices.push(top, top + 1, top + 2);

    const bot = mesh.positions.length / 3;
    mesh.positions.push(0, -hy, 0, x1, -hy, z1, x0, -hy, z0);
    for (let k = 0; k < 3; k++) {
      mesh.normals.push(0, -1, 0);
      mesh.colors.push(color[0] * 0.7, color[1] * 0.7, color[2] * 0.7);
      mesh.uvs.push(0.5, 0.5);
    }
    mesh.indices.push(bot, bot + 1, bot + 2);
  }
  return finalizeMesh(mesh);
}

export function transformMeshData(data, tx, ty, tz, colorOverride = null) {
  const out = createMeshData();
  for (let i = 0; i < data.positions.length; i += 3) {
    out.positions.push(data.positions[i] + tx, data.positions[i + 1] + ty, data.positions[i + 2] + tz);
    out.normals.push(data.normals[i], data.normals[i + 1], data.normals[i + 2]);
    if (colorOverride) out.colors.push(colorOverride[0], colorOverride[1], colorOverride[2]);
    else out.colors.push(data.colors[i], data.colors[i + 1], data.colors[i + 2]);
  }
  out.uvs.push(...data.uvs);
  out.indices.push(...data.indices);
  return out;
}

export function appendMesh(target, source) {
  const base = target.positions.length / 3;
  target.positions.push(...source.positions);
  target.normals.push(...source.normals);
  target.colors.push(...source.colors);
  target.uvs.push(...source.uvs);
  for (let i = 0; i < source.indices.length; i++) target.indices.push(source.indices[i] + base);
  return target;
}

function boxData(w, h, d, color) {
  const finalized = createBox(w, h, d, color);
  return {
    positions: Array.from(finalized.positions),
    normals: Array.from(finalized.normals),
    colors: Array.from(finalized.colors),
    uvs: Array.from(finalized.uvs),
    indices: Array.from(finalized.indices),
  };
}

/** Low-poly humanoid built from boxes. Origin is at the feet. */
export function createHumanoid(palette = {}) {
  const suit = palette.suit || [0.18, 0.22, 0.28];
  const skin = palette.skin || [0.72, 0.58, 0.46];
  const accent = palette.accent || [0.12, 0.12, 0.14];
  const boot = palette.boot || [0.08, 0.08, 0.09];
  const mesh = createMeshData();
  const parts = [
    [boxData(0.42, 0.55, 0.26, suit), 0, 0.95, 0],
    [boxData(0.28, 0.28, 0.28, skin), 0, 1.38, 0],
    [boxData(0.32, 0.12, 0.3, accent), 0, 1.54, 0],
    [boxData(0.14, 0.5, 0.14, suit), -0.3, 0.95, 0],
    [boxData(0.14, 0.5, 0.14, suit), 0.3, 0.95, 0],
    [boxData(0.16, 0.55, 0.16, suit), -0.12, 0.4, 0],
    [boxData(0.16, 0.55, 0.16, suit), 0.12, 0.4, 0],
    [boxData(0.18, 0.12, 0.26, boot), -0.12, 0.08, 0.04],
    [boxData(0.18, 0.12, 0.26, boot), 0.12, 0.08, 0.04],
  ];
  for (const [data, x, y, z] of parts) {
    appendMesh(mesh, transformMeshData(data, x, y, z));
  }
  return finalizeMesh(mesh);
}

export function createConeMarker(color = [1, 0.85, 0.2]) {
  const mesh = createMeshData();
  const h = 0.45;
  const r = 0.16;
  const top = [0, h, 0];
  const segs = 6;
  for (let i = 0; i < segs; i++) {
    const a0 = (i / segs) * Math.PI * 2;
    const a1 = ((i + 1) / segs) * Math.PI * 2;
    const p0 = [Math.cos(a0) * r, 0, Math.sin(a0) * r];
    const p1 = [Math.cos(a1) * r, 0, Math.sin(a1) * r];
    const base = mesh.positions.length / 3;
    mesh.positions.push(top[0], top[1], top[2], p0[0], p0[1], p0[2], p1[0], p1[1], p1[2]);
    for (let k = 0; k < 3; k++) {
      mesh.normals.push(0, 0.4, 0);
      mesh.colors.push(color[0], color[1], color[2]);
      mesh.uvs.push(0, 0);
    }
    mesh.indices.push(base, base + 1, base + 2);
  }
  return finalizeMesh(mesh);
}
