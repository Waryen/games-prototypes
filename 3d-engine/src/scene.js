import { Mat4 } from "./math.js";

let nextId = 1;

export class Entity {
  constructor(opts = {}) {
    this.id = nextId++;
    this.name = opts.name || `entity-${this.id}`;
    this.mesh = opts.mesh || null;
    this.texture = opts.texture || null;
    this.tint = opts.tint || [1, 1, 1];
    this.position = opts.position ? Float32Array.from(opts.position) : new Float32Array([0, 0, 0]);
    this.rotationX = opts.rotationX || 0;
    this.rotationY = opts.rotationY || 0;
    this.rotationZ = opts.rotationZ || 0;
    this.scale = opts.scale ? Float32Array.from(opts.scale) : new Float32Array([1, 1, 1]);
    this.visible = opts.visible !== false;
    this.unlit = !!opts.unlit;
    this.parent = null;
    this.children = [];
    this.userData = opts.userData || {};
    this._world = Mat4.create();
    this._local = Mat4.create();
  }

  add(child) {
    if (child.parent) child.parent.remove(child);
    child.parent = this;
    this.children.push(child);
    return child;
  }

  remove(child) {
    const i = this.children.indexOf(child);
    if (i >= 0) this.children.splice(i, 1);
    child.parent = null;
  }

  computeLocalMatrix(out) {
    return Mat4.fromTRSEuler(out, this.position, this.rotationX, this.rotationY, this.rotationZ, this.scale);
  }

  computeWorldMatrix(out) {
    this.computeLocalMatrix(this._local);
    if (this.parent) {
      this.parent.computeWorldMatrix(this._world);
      Mat4.multiply(out, this._world, this._local);
    } else {
      Mat4.copy(out, this._local);
    }
    return out;
  }
}

export class Scene {
  constructor() {
    this.entities = [];
  }

  add(entity) {
    this.entities.push(entity);
    return entity;
  }

  remove(entity) {
    const i = this.entities.indexOf(entity);
    if (i >= 0) this.entities.splice(i, 1);
  }

  clear() {
    this.entities.length = 0;
  }

  traverse(fn) {
    const walk = (entity) => {
      fn(entity);
      for (const child of entity.children) walk(child);
    };
    for (const entity of this.entities) walk(entity);
  }
}
