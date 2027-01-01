import { Renderer } from "./renderer.js";
import { Scene } from "./scene.js";
import { Camera } from "./camera.js";
import { Input } from "./input.js";
import { GameLoop } from "./loop.js";
import { AudioBus } from "./audio.js";
import { Overlay } from "./hud.js";

export class Engine {
  constructor(options = {}) {
    this.canvas = options.canvas;
    this.hudCanvas = options.hudCanvas;
    this.renderer = new Renderer(this.canvas, options);
    this.scene = new Scene();
    this.camera = new Camera(options.camera);
    this.input = new Input(window);
    this.audio = new AudioBus();
    this.overlay = this.hudCanvas ? new Overlay(this.hudCanvas) : null;
    this.loop = null;
    this._onResize = () => this.resize();
    window.addEventListener("resize", this._onResize);
    this.resize();
  }

  resize() {
    const parent = this.canvas.parentElement || document.body;
    const w = parent.clientWidth || window.innerWidth;
    const h = parent.clientHeight || window.innerHeight;
    const pr = Math.min(window.devicePixelRatio || 1, 2);
    this.renderer.resize(w, h, pr);
    if (this.overlay) this.overlay.resize(w, h, pr);
    this.cssWidth = w;
    this.cssHeight = h;
  }

  start({ update, render }) {
    this.loop = new GameLoop({
      update: (dt, time) => {
        update(dt, time);
        this.input.endFrame();
      },
      render: (alpha, frameDt) => {
        render(alpha, frameDt);
      },
    });
    this.loop.start();
  }

  stop() {
    this.loop?.stop();
  }

  drawScene() {
    this.renderer.begin(this.camera);
    this.scene.traverse((entity) => this.renderer.draw(entity));
    this.renderer.end();
  }

  dispose() {
    this.stop();
    this.input.dispose();
    window.removeEventListener("resize", this._onResize);
  }
}

export function createEngine(options) {
  return new Engine(options);
}
