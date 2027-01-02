/** Tiny WebAudio helper. All sounds are synthesized at runtime. */

export class AudioBus {
  constructor() {
    this.ctx = null;
    this.master = null;
    this.musicGain = null;
    this.sfxGain = null;
    this.muted = false;
    this._musicNodes = [];
  }

  unlock() {
    if (!this.ctx) {
      const Ctx = window.AudioContext || window.webkitAudioContext;
      if (!Ctx) return;
      this.ctx = new Ctx();
      this.master = this.ctx.createGain();
      this.master.gain.value = 0.7;
      this.master.connect(this.ctx.destination);
      this.sfxGain = this.ctx.createGain();
      this.sfxGain.gain.value = 0.9;
      this.sfxGain.connect(this.master);
      this.musicGain = this.ctx.createGain();
      this.musicGain.gain.value = 0.22;
      this.musicGain.connect(this.master);
    }
    if (this.ctx.state === "suspended") this.ctx.resume();
  }

  setMuted(muted) {
    this.muted = muted;
    if (this.master) this.master.gain.value = muted ? 0 : 0.7;
  }

  _now() {
    return this.ctx ? this.ctx.currentTime : 0;
  }

  tone({ freq = 440, dur = 0.12, type = "square", gain = 0.08, slide = 0, dest = null } = {}) {
    if (!this.ctx) return;
    const t = this._now();
    const osc = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(freq, t);
    if (slide) osc.frequency.exponentialRampToValueAtTime(Math.max(40, freq + slide), t + dur);
    g.gain.setValueAtTime(gain, t);
    g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    osc.connect(g);
    g.connect(dest || this.sfxGain);
    osc.start(t);
    osc.stop(t + dur + 0.02);
  }

  noise({ dur = 0.12, gain = 0.12, hp = 400, lp = 4000 } = {}) {
    if (!this.ctx) return;
    const t = this._now();
    const len = Math.max(1, Math.floor(this.ctx.sampleRate * dur));
    const buffer = this.ctx.createBuffer(1, len, this.ctx.sampleRate);
    const data = buffer.getChannelData(0);
    for (let i = 0; i < len; i++) data[i] = Math.random() * 2 - 1;
    const src = this.ctx.createBufferSource();
    src.buffer = buffer;
    const filter = this.ctx.createBiquadFilter();
    filter.type = "bandpass";
    filter.frequency.value = (hp + lp) / 2;
    const g = this.ctx.createGain();
    g.gain.setValueAtTime(gain, t);
    g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    src.connect(filter);
    filter.connect(g);
    g.connect(this.sfxGain);
    src.start(t);
  }

  footstep(crouch = false) {
    this.noise({ dur: crouch ? 0.05 : 0.07, gain: crouch ? 0.03 : 0.06, hp: 200, lp: 900 });
  }

  gunshot() {
    this.noise({ dur: 0.16, gain: 0.28, hp: 300, lp: 5000 });
    this.tone({ freq: 140, dur: 0.12, type: "sawtooth", gain: 0.12, slide: -80 });
  }

  hit() {
    this.tone({ freq: 220, dur: 0.08, type: "square", gain: 0.07, slide: -80 });
  }

  alert() {
    this.tone({ freq: 880, dur: 0.09, type: "square", gain: 0.08 });
    setTimeout(() => this.tone({ freq: 1174, dur: 0.12, type: "square", gain: 0.08 }), 90);
  }

  suspicious() {
    this.tone({ freq: 620, dur: 0.1, type: "triangle", gain: 0.06 });
  }

  codecBeep() {
    this.tone({ freq: 980, dur: 0.05, type: "square", gain: 0.05 });
  }

  uiConfirm() {
    this.tone({ freq: 520, dur: 0.08, type: "square", gain: 0.06 });
    this.tone({ freq: 780, dur: 0.1, type: "square", gain: 0.05 });
  }

  pickup() {
    this.tone({ freq: 660, dur: 0.08, type: "triangle", gain: 0.06 });
  }

  disarmTick() {
    this.tone({ freq: 1200, dur: 0.04, type: "square", gain: 0.04 });
  }

  explosion() {
    this.noise({ dur: 0.6, gain: 0.35, hp: 80, lp: 1800 });
    this.tone({ freq: 70, dur: 0.5, type: "sawtooth", gain: 0.16, slide: -40 });
  }

  startFactoryMusic() {
    if (!this.ctx || this._musicNodes.length) return;
    const t = this._now();
    const makeDrone = (freq, type, gain) => {
      const osc = this.ctx.createOscillator();
      const g = this.ctx.createGain();
      osc.type = type;
      osc.frequency.value = freq;
      g.gain.value = gain;
      osc.connect(g);
      g.connect(this.musicGain);
      osc.start(t);
      this._musicNodes.push(osc, g);
    };
    makeDrone(55, "sine", 0.18);
    makeDrone(82.5, "triangle", 0.08);
    makeDrone(110, "sine", 0.05);

    const pulse = this.ctx.createOscillator();
    const pg = this.ctx.createGain();
    const lfo = this.ctx.createOscillator();
    const lfoGain = this.ctx.createGain();
    pulse.type = "square";
    pulse.frequency.value = 46;
    pg.gain.value = 0.03;
    lfo.frequency.value = 0.25;
    lfoGain.gain.value = 0.025;
    lfo.connect(lfoGain);
    lfoGain.connect(pg.gain);
    pulse.connect(pg);
    pg.connect(this.musicGain);
    pulse.start(t);
    lfo.start(t);
    this._musicNodes.push(pulse, pg, lfo, lfoGain);
  }

  stopMusic() {
    for (const node of this._musicNodes) {
      try { node.stop?.(); } catch { /* already stopped */ }
      try { node.disconnect?.(); } catch { /* ignore */ }
    }
    this._musicNodes = [];
  }
}
