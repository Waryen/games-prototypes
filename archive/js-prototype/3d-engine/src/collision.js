/** 2D XZ collision and line-of-sight helpers. Boxes are {minX,maxX,minZ,maxZ}. */

export function aabbFromCenter(x, z, w, d) {
  return {
    minX: x - w / 2,
    maxX: x + w / 2,
    minZ: z - d / 2,
    maxZ: z + d / 2,
  };
}

export function pointInAABB(x, z, box) {
  return x >= box.minX && x <= box.maxX && z >= box.minZ && z <= box.maxZ;
}

export function circleHitsAABB(x, z, radius, box) {
  const cx = Math.max(box.minX, Math.min(x, box.maxX));
  const cz = Math.max(box.minZ, Math.min(z, box.maxZ));
  const dx = x - cx;
  const dz = z - cz;
  return dx * dx + dz * dz < radius * radius;
}

export function resolveCircleAABBs(x, z, radius, boxes, iterations = 3) {
  let px = x;
  let pz = z;
  for (let n = 0; n < iterations; n++) {
    for (const box of boxes) {
      const cx = Math.max(box.minX, Math.min(px, box.maxX));
      const cz = Math.max(box.minZ, Math.min(pz, box.maxZ));
      let dx = px - cx;
      let dz = pz - cz;
      const distSq = dx * dx + dz * dz;
      if (distSq >= radius * radius) continue;
      if (distSq < 1e-8) {
        const left = px - box.minX;
        const right = box.maxX - px;
        const top = pz - box.minZ;
        const bot = box.maxZ - pz;
        const m = Math.min(left, right, top, bot);
        if (m === left) px = box.minX - radius;
        else if (m === right) px = box.maxX + radius;
        else if (m === top) pz = box.minZ - radius;
        else pz = box.maxZ + radius;
      } else {
        const dist = Math.sqrt(distSq);
        const push = (radius - dist) / dist;
        px += dx * push;
        pz += dz * push;
      }
    }
  }
  return { x: px, z: pz };
}

export function segmentHitsAABB(x0, z0, x1, z1, box) {
  const dx = x1 - x0;
  const dz = z1 - z0;
  let tmin = 0;
  let tmax = 1;
  const clip = (p, q) => {
    if (Math.abs(p) < 1e-8) return q >= 0;
    const r = q / p;
    if (p < 0) {
      if (r > tmax) return false;
      if (r > tmin) tmin = r;
    } else {
      if (r < tmin) return false;
      if (r < tmax) tmax = r;
    }
    return true;
  };
  if (!clip(-dx, x0 - box.minX)) return false;
  if (!clip(dx, box.maxX - x0)) return false;
  if (!clip(-dz, z0 - box.minZ)) return false;
  if (!clip(dz, box.maxZ - z0)) return false;
  return tmax >= tmin;
}

export function lineOfSight(x0, z0, x1, z1, boxes) {
  for (const box of boxes) {
    if (segmentHitsAABB(x0, z0, x1, z1, box)) return false;
  }
  return true;
}

export function raycastAABBs(x0, z0, dx, dz, maxDist, boxes) {
  const len = Math.hypot(dx, dz) || 1;
  const x1 = x0 + (dx / len) * maxDist;
  const z1 = z0 + (dz / len) * maxDist;
  let best = maxDist;
  let hit = null;
  for (const box of boxes) {
    if (!segmentHitsAABB(x0, z0, x1, z1, box)) continue;
    const hx = Math.max(box.minX, Math.min(x0, box.maxX));
    const hz = Math.max(box.minZ, Math.min(z0, box.maxZ));
    const dist = Math.hypot(hx - x0, hz - z0);
    if (dist < best) {
      best = dist;
      hit = box;
    }
  }
  return { dist: best, box: hit, x: x0 + (dx / len) * best, z: z0 + (dz / len) * best };
}

export function inVisionCone(ox, oz, yaw, tx, tz, range, halfFov) {
  const dx = tx - ox;
  const dz = tz - oz;
  const dist = Math.hypot(dx, dz);
  if (dist > range || dist < 1e-4) return dist <= range;
  const ang = Math.atan2(dx, dz);
  let diff = ang - yaw;
  while (diff > Math.PI) diff -= Math.PI * 2;
  while (diff < -Math.PI) diff += Math.PI * 2;
  return Math.abs(diff) <= halfFov;
}

export function nearestWallDistance(x, z, boxes) {
  let best = Infinity;
  let nx = 0;
  let nz = 0;
  for (const box of boxes) {
    const cx = Math.max(box.minX, Math.min(x, box.maxX));
    const cz = Math.max(box.minZ, Math.min(z, box.maxZ));
    const dx = x - cx;
    const dz = z - cz;
    const dist = Math.hypot(dx, dz);
    if (dist < best) {
      best = dist;
      if (dist > 1e-5) {
        nx = dx / dist;
        nz = dz / dist;
      }
    }
  }
  return { dist: best, nx, nz };
}
