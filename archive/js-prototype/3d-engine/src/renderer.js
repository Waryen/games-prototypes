import { Mat4, Vec3 } from "./math.js";
import { SCENE_VS, SCENE_FS, BLIT_VS, BLIT_FS } from "./shaders.js";

function compile(gl, type, src) {
  const sh = gl.createShader(type);
  gl.shaderSource(sh, src);
  gl.compileShader(sh);
  if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
    const log = gl.getShaderInfoLog(sh);
    gl.deleteShader(sh);
    throw new Error(`Shader compile failed: ${log}`);
  }
  return sh;
}

function link(gl, vsSrc, fsSrc) {
  const vs = compile(gl, gl.VERTEX_SHADER, vsSrc);
  const fs = compile(gl, gl.FRAGMENT_SHADER, fsSrc);
  const prog = gl.createProgram();
  gl.attachShader(prog, vs);
  gl.attachShader(prog, fs);
  gl.linkProgram(prog);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
    throw new Error(`Program link failed: ${gl.getProgramInfoLog(prog)}`);
  }
  gl.deleteShader(vs);
  gl.deleteShader(fs);
  return prog;
}

export class Renderer {
  constructor(canvas, options = {}) {
    this.canvas = canvas;
    this.gl = canvas.getContext("webgl2", {
      antialias: false,
      alpha: false,
      preserveDrawingBuffer: !!options.preserveDrawingBuffer,
    });
    if (!this.gl) throw new Error("WebGL2 is required");
    this.psx = options.psx !== false;
    this.internalWidth = options.internalWidth || 640;
    this.internalHeight = options.internalHeight || 360;
    this.clearColor = options.clearColor || [0.05, 0.06, 0.07];
    this.fogColor = options.fogColor || [0.07, 0.08, 0.09];
    this.fogNear = options.fogNear ?? 18;
    this.fogFar = options.fogFar ?? 42;
    this.ambient = options.ambient || [0.28, 0.3, 0.32];
    this.lightDir = options.lightDir || [0.35, 0.85, 0.4];
    this.meshes = new WeakMap();
    this.viewProj = Mat4.create();
    this.model = Mat4.create();
    this._init();
  }

  _init() {
    const gl = this.gl;
    this.sceneProg = link(gl, SCENE_VS, SCENE_FS);
    this.blitProg = link(gl, BLIT_VS, BLIT_FS);
    this.u = {
      model: gl.getUniformLocation(this.sceneProg, "uModel"),
      viewProj: gl.getUniformLocation(this.sceneProg, "uViewProj"),
      snap: gl.getUniformLocation(this.sceneProg, "uSnap"),
      snapRes: gl.getUniformLocation(this.sceneProg, "uSnapRes"),
      lightDir: gl.getUniformLocation(this.sceneProg, "uLightDir"),
      ambient: gl.getUniformLocation(this.sceneProg, "uAmbient"),
      tint: gl.getUniformLocation(this.sceneProg, "uTint"),
      tex: gl.getUniformLocation(this.sceneProg, "uTex"),
      useTex: gl.getUniformLocation(this.sceneProg, "uUseTex"),
      fogNear: gl.getUniformLocation(this.sceneProg, "uFogNear"),
      fogFar: gl.getUniformLocation(this.sceneProg, "uFogFar"),
      fogColor: gl.getUniformLocation(this.sceneProg, "uFogColor"),
      camPos: gl.getUniformLocation(this.sceneProg, "uCamPos"),
      dither: gl.getUniformLocation(this.sceneProg, "uDither"),
      blitTex: gl.getUniformLocation(this.blitProg, "uTex"),
    };

    this.whiteTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.whiteTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array([255, 255, 255, 255]));
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);

    this.blitVao = gl.createVertexArray();
    gl.bindVertexArray(this.blitVao);
    const quad = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, quad);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    gl.bindVertexArray(null);

    this._createTarget();
    gl.enable(gl.DEPTH_TEST);
    gl.enable(gl.CULL_FACE);
    gl.cullFace(gl.BACK);
  }

  _createTarget() {
    const gl = this.gl;
    if (this.fbo) {
      gl.deleteFramebuffer(this.fbo);
      gl.deleteTexture(this.colorTex);
      gl.deleteRenderbuffer(this.depthRb);
    }
    this.colorTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.colorTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, this.internalWidth, this.internalHeight, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);

    this.depthRb = gl.createRenderbuffer();
    gl.bindRenderbuffer(gl.RENDERBUFFER, this.depthRb);
    gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT16, this.internalWidth, this.internalHeight);

    this.fbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, this.colorTex, 0);
    gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, this.depthRb);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  resize(cssWidth, cssHeight, pixelRatio = 1) {
    const w = Math.max(1, Math.floor(cssWidth * pixelRatio));
    const h = Math.max(1, Math.floor(cssHeight * pixelRatio));
    if (this.canvas.width !== w || this.canvas.height !== h) {
      this.canvas.width = w;
      this.canvas.height = h;
    }
  }

  uploadMesh(mesh) {
    if (this.meshes.has(mesh)) return this.meshes.get(mesh);
    const gl = this.gl;
    const vao = gl.createVertexArray();
    gl.bindVertexArray(vao);

    const bindAttr = (loc, data, size) => {
      const buf = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, buf);
      gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, gl.FLOAT, false, 0, 0);
    };
    bindAttr(0, mesh.positions, 3);
    bindAttr(1, mesh.normals, 3);
    bindAttr(2, mesh.colors, 3);
    bindAttr(3, mesh.uvs, 2);

    const ibo = gl.createBuffer();
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, mesh.indices, gl.STATIC_DRAW);
    gl.bindVertexArray(null);

    const gpu = {
      vao,
      indexCount: mesh.indexCount,
      indexType: mesh.indices instanceof Uint32Array ? gl.UNSIGNED_INT : gl.UNSIGNED_SHORT,
    };
    this.meshes.set(mesh, gpu);
    return gpu;
  }

  begin(camera) {
    const gl = this.gl;
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.psx ? this.fbo : null);
    gl.viewport(0, 0, this.psx ? this.internalWidth : this.canvas.width, this.psx ? this.internalHeight : this.canvas.height);
    gl.clearColor(this.clearColor[0], this.clearColor[1], this.clearColor[2], 1);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    camera.updateMatrices(this.psx ? this.internalWidth / this.internalHeight : this.canvas.width / this.canvas.height);
    Mat4.copy(this.viewProj, camera.viewProj);

    gl.useProgram(this.sceneProg);
    gl.uniformMatrix4fv(this.u.viewProj, false, this.viewProj);
    gl.uniform1f(this.u.snap, this.psx ? 1 : 0);
    gl.uniform2f(this.u.snapRes, this.internalWidth * 0.5, this.internalHeight * 0.5);
    gl.uniform3fv(this.u.lightDir, this.lightDir);
    gl.uniform3fv(this.u.ambient, this.ambient);
    gl.uniform1f(this.u.fogNear, this.fogNear);
    gl.uniform1f(this.u.fogFar, this.fogFar);
    gl.uniform3fv(this.u.fogColor, this.fogColor);
    gl.uniform3fv(this.u.camPos, camera.position);
    gl.uniform1f(this.u.dither, this.psx ? 1 : 0);
    gl.uniform1i(this.u.tex, 0);
  }

  draw(entity) {
    if (!entity.visible || !entity.mesh) return;
    const gl = this.gl;
    const gpu = this.uploadMesh(entity.mesh);
    entity.computeWorldMatrix(this.model);
    gl.uniformMatrix4fv(this.u.model, false, this.model);
    const tint = entity.tint || [1, 1, 1];
    gl.uniform3fv(this.u.tint, tint);
    gl.activeTexture(gl.TEXTURE0);
    if (entity.texture) {
      gl.bindTexture(gl.TEXTURE_2D, entity.texture);
      gl.uniform1f(this.u.useTex, 1);
    } else {
      gl.bindTexture(gl.TEXTURE_2D, this.whiteTex);
      gl.uniform1f(this.u.useTex, 0);
    }
    if (entity.unlit) {
      gl.uniform3fv(this.u.ambient, [1, 1, 1]);
    }
    gl.bindVertexArray(gpu.vao);
    gl.drawElements(gl.TRIANGLES, gpu.indexCount, gpu.indexType, 0);
    if (entity.unlit) {
      gl.uniform3fv(this.u.ambient, this.ambient);
    }
  }

  end() {
    if (!this.psx) return;
    const gl = this.gl;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.disable(gl.DEPTH_TEST);
    gl.useProgram(this.blitProg);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, this.colorTex);
    gl.uniform1i(this.u.blitTex, 0);
    gl.bindVertexArray(this.blitVao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.DEPTH_TEST);
    gl.bindVertexArray(null);
  }

  /** Read a pixel from the presented canvas. Useful for tests. */
  samplePixel(x, y) {
    const gl = this.gl;
    const px = Math.max(0, Math.min(this.canvas.width - 1, x | 0));
    const py = Math.max(0, Math.min(this.canvas.height - 1, y | 0));
    const buf = new Uint8Array(4);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.readPixels(px, py, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, buf);
    return buf;
  }

  sampleCenter() {
    return this.samplePixel(this.canvas.width / 2, this.canvas.height / 2);
  }
}

export function averageLuma(rgba) {
  return (rgba[0] + rgba[1] + rgba[2]) / 3;
}

export { Vec3 };
