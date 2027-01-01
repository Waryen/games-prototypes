import { Mat4, Vec3, lerp } from "./math.js";

export class Camera {
  constructor(opts = {}) {
    this.position = Vec3.create(opts.x || 0, opts.y || 12, opts.z || 10);
    this.target = Vec3.create(opts.tx || 0, opts.ty || 0, opts.tz || 0);
    this.up = Vec3.create(0, 1, 0);
    this.fov = opts.fov || Math.PI / 3.4;
    this.near = opts.near || 0.1;
    this.far = opts.far || 80;
    this.view = Mat4.create();
    this.proj = Mat4.create();
    this.viewProj = Mat4.create();
    this._desiredPos = Vec3.create();
    this._desiredTarget = Vec3.create();
  }

  updateMatrices(aspect) {
    Mat4.perspective(this.proj, this.fov, aspect, this.near, this.far);
    Mat4.lookAt(this.view, this.position, this.target, this.up);
    Mat4.multiply(this.viewProj, this.proj, this.view);
  }

  followTopDown(focus, dt, opts = {}) {
    const height = opts.height ?? 13.5;
    const back = opts.back ?? 9.5;
    const lookY = opts.lookY ?? 0.8;
    const lag = opts.lag ?? 8;
    Vec3.set(this._desiredPos, focus[0], focus[1] + height, focus[2] + back);
    Vec3.set(this._desiredTarget, focus[0], focus[1] + lookY, focus[2]);
    const t = 1 - Math.exp(-lag * dt);
    Vec3.lerp(this.position, this.position, this._desiredPos, t);
    Vec3.lerp(this.target, this.target, this._desiredTarget, t);
  }

  snapFollow(focus, opts = {}) {
    const height = opts.height ?? 13.5;
    const back = opts.back ?? 9.5;
    const lookY = opts.lookY ?? 0.8;
    Vec3.set(this.position, focus[0], focus[1] + height, focus[2] + back);
    Vec3.set(this.target, focus[0], focus[1] + lookY, focus[2]);
  }
}

export function lerpCamera(camera, alpha) {
  return lerp;
}
