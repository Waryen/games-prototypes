export class Overlay {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext("2d");
  }

  resize(cssWidth, cssHeight, pixelRatio = 1) {
    const w = Math.max(1, Math.floor(cssWidth * pixelRatio));
    const h = Math.max(1, Math.floor(cssHeight * pixelRatio));
    if (this.canvas.width !== w || this.canvas.height !== h) {
      this.canvas.width = w;
      this.canvas.height = h;
    }
    this.ctx.setTransform(pixelRatio, 0, 0, pixelRatio, 0, 0);
    this.width = cssWidth;
    this.height = cssHeight;
  }

  clear() {
    this.ctx.clearRect(0, 0, this.width, this.height);
  }

  rect(x, y, w, h, fill) {
    this.ctx.fillStyle = fill;
    this.ctx.fillRect(x, y, w, h);
  }

  strokeRect(x, y, w, h, stroke, line = 1) {
    this.ctx.strokeStyle = stroke;
    this.ctx.lineWidth = line;
    this.ctx.strokeRect(x, y, w, h);
  }

  text(str, x, y, opts = {}) {
    const ctx = this.ctx;
    ctx.font = opts.font || "14px monospace";
    ctx.fillStyle = opts.color || "#d7e0c8";
    ctx.textAlign = opts.align || "left";
    ctx.textBaseline = opts.baseline || "top";
    ctx.fillText(str, x, y);
  }

  wrapText(str, x, y, maxWidth, lineHeight, opts = {}) {
    const words = String(str).split(/\s+/);
    let line = "";
    let yy = y;
    this.ctx.font = opts.font || "14px monospace";
    for (const word of words) {
      const test = line ? `${line} ${word}` : word;
      if (this.ctx.measureText(test).width > maxWidth && line) {
        this.text(line, x, yy, opts);
        line = word;
        yy += lineHeight;
      } else {
        line = test;
      }
    }
    if (line) this.text(line, x, yy, opts);
    return yy + lineHeight;
  }
}
