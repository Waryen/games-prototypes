export class GameLoop {
  constructor({ update, render, hz = 60 }) {
    this.update = update;
    this.render = render;
    this.step = 1 / hz;
    this.running = false;
    this.acc = 0;
    this.last = 0;
    this.raf = 0;
    this.time = 0;
    this._tick = this._tick.bind(this);
  }

  start() {
    if (this.running) return;
    this.running = true;
    this.last = performance.now();
    this.raf = requestAnimationFrame(this._tick);
  }

  stop() {
    this.running = false;
    cancelAnimationFrame(this.raf);
  }

  _tick(now) {
    if (!this.running) return;
    let frame = (now - this.last) / 1000;
    this.last = now;
    if (frame > 0.1) frame = 0.1;
    this.acc += frame;
    let steps = 0;
    while (this.acc >= this.step && steps < 5) {
      this.update(this.step, this.time);
      this.time += this.step;
      this.acc -= this.step;
      steps++;
    }
    const alpha = this.acc / this.step;
    this.render(alpha, frame);
    this.raf = requestAnimationFrame(this._tick);
  }
}
