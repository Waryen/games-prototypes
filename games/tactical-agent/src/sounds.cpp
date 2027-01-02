#include "sounds.hpp"

#include <future>
#include <vector>

using namespace eng;

namespace {

// ------------------------------------------------------------------ effects
SoundBuffer makeSfx(Sfx id) {
  SoundBuffer b(0.5f);
  Voice v;
  auto noise = [&](float t, float dur, float vol, float cut, float cutEnd, Env e, float hp = 0, uint32_t seed = 1) {
    Voice n;
    n.vol = vol;
    n.cutoff = cut;
    n.cutoffEnd = cutEnd;
    n.env = e;
    n.highpass = hp;
    b.noise(t, dur, n, seed);
  };
  auto tone = [&](float t, float dur, float hz, float vol, Osc w, Env e, float slide = 0, float cut = 0) {
    Voice n;
    n.wave = w;
    n.vol = vol;
    n.env = e;
    n.slide = slide;
    n.cutoff = cut;
    b.note(t, dur, hz, n);
  };
  const Env hit{0.001f, 0.06f, 0.0f, 0.02f}, tail{0.001f, 0.25f, 0.0f, 0.05f}, hold{0.005f, 0.03f, 0.8f, 0.04f};
  float peak = 0.85f;
  switch (id) {
    case Sfx::StepSoft:
      b.resize(0.16f);
      noise(0, 0.07f, 0.8f, 700, 250, hit);
      tone(0, 0.05f, 85, 0.6f, Osc::Sine, hit, -7);
      peak = 0.35f;
      break;
    case Sfx::StepMetal:
      b.resize(0.4f);
      noise(0, 0.05f, 0.6f, 2400, 900, hit);
      for (float f : {412.0f, 655.0f, 1133.0f, 1741.0f}) tone(0, 0.2f, f, 0.16f, Osc::Sine, tail);
      b.reverb(0.35f, 0.5f);
      peak = 0.5f;
      break;
    case Sfx::StepCrawl:
      b.resize(0.25f);
      noise(0, 0.18f, 0.6f, 900, 300, {0.05f, 0.1f, 0.0f, 0.05f});
      peak = 0.22f;
      break;
    case Sfx::Shot:
      b.resize(1.0f);
      noise(0, 0.5f, 1.3f, 6000, 300, {0.0005f, 0.16f, 0.06f, 0.2f});
      tone(0, 0.14f, 190, 1.0f, Osc::Sine, hit, -22);
      b.drive(2.2f);
      b.reverb(0.5f, 1.1f);
      break;
    case Sfx::ShotSilenced:
      b.resize(0.4f);
      noise(0, 0.09f, 0.9f, 1900, 500, {0.001f, 0.06f, 0.0f, 0.03f});
      noise(0.05f, 0.03f, 0.4f, 5000, 3000, hit, 1500, 4);
      tone(0, 0.06f, 240, 0.5f, Osc::Sine, hit, -12);
      peak = 0.5f;
      break;
    case Sfx::Rifle:
      b.resize(0.7f);
      noise(0, 0.25f, 1.4f, 7000, 500, {0.0005f, 0.09f, 0.05f, 0.12f});
      tone(0, 0.09f, 240, 1.0f, Osc::Triangle, hit, -24);
      b.drive(2.6f);
      b.reverb(0.35f, 0.7f);
      peak = 0.7f;
      break;
    case Sfx::Empty:
      b.resize(0.15f);
      noise(0, 0.02f, 0.8f, 5000, 3000, hit, 900);
      tone(0.03f, 0.03f, 1900, 0.3f, Osc::Square, hit);
      peak = 0.4f;
      break;
    case Sfx::Ricochet:
      b.resize(0.6f);
      tone(0, 0.35f, 2600, 0.5f, Osc::Sine, {0.001f, 0.3f, 0.0f, 0.05f}, -14);
      noise(0, 0.05f, 0.8f, 6000, 2000, hit);
      b.reverb(0.4f, 0.6f);
      peak = 0.5f;
      break;
    case Sfx::Flesh:
      b.resize(0.25f);
      noise(0, 0.12f, 1, 1100, 200, tail);
      tone(0, 0.1f, 130, 0.8f, Osc::Sine, tail, -14);
      peak = 0.7f;
      break;
    case Sfx::Hurt:  // short formant-like grunt
      b.resize(0.45f);
      tone(0, 0.2f, 150, 0.8f, Osc::Saw, {0.01f, 0.18f, 0.1f, 0.06f}, -5, 900);
      tone(0, 0.2f, 152, 0.5f, Osc::Pulse, {0.01f, 0.18f, 0.1f, 0.06f}, -5, 1500);
      noise(0, 0.14f, 0.25f, 1500, 600, tail);
      b.reverb(0.2f, 0.4f);
      peak = 0.65f;
      break;
    case Sfx::Alert: {  // rising dissonant brass stab
      b.resize(1.5f);
      const float chord[] = {53, 59, 64, 70, 76};
      for (float m : chord) {
        Voice s;
        s.wave = Osc::Saw;
        s.detune = 0.18f;
        s.vol = 0.35f;
        s.env = {0.004f, 0.5f, 0.15f, 0.35f};
        s.cutoff = 6500;
        s.cutoffEnd = 900;
        s.slide = 0.6f;
        b.note(0, 0.55f, midiHz(m), s, (uint32_t)m);
      }
      tone(0, 0.5f, 1865, 0.35f, Osc::Square, {0.002f, 0.3f, 0.1f, 0.2f}, 0, 5000);
      noise(0, 0.06f, 0.9f, 8000, 2000, hit);
      b.drive(1.6f);
      b.reverb(0.55f, 1.2f);
      break;
    }
    case Sfx::Suspicious:
      b.resize(0.8f);
      tone(0, 0.11f, 520, 0.5f, Osc::Triangle, hold, 2);
      tone(0.13f, 0.22f, 780, 0.5f, Osc::Triangle, hold, 3);
      b.reverb(0.4f, 0.8f);
      peak = 0.6f;
      break;
    case Sfx::Ring:
      b.resize(1.1f);
      for (int k = 0; k < 2; k++)
        for (int i = 0; i < 9; i++) tone(k * 0.42f + i * 0.03f, 0.022f, i & 1 ? 1180.0f : 940.0f, 0.5f, Osc::Square, {0.001f, 0.01f, 0.8f, 0.004f}, 0, 4200);
      peak = 0.5f;
      break;
    case Sfx::Blip:
      b.resize(0.05f);
      tone(0, 0.018f, 1320, 0.5f, Osc::Square, {0.001f, 0.01f, 0.5f, 0.008f}, 0, 3600);
      peak = 0.16f;
      break;
    case Sfx::CodecOn:
      b.resize(0.5f);
      noise(0, 0.3f, 0.5f, 3500, 900, {0.01f, 0.25f, 0.0f, 0.04f}, 400);
      tone(0, 0.22f, 300, 0.4f, Osc::Square, hold, 24, 3000);
      peak = 0.45f;
      break;
    case Sfx::CodecOff:
      b.resize(0.4f);
      tone(0, 0.18f, 1200, 0.4f, Osc::Square, hold, -26, 3000);
      noise(0.1f, 0.15f, 0.5f, 3000, 600, tail, 400);
      peak = 0.45f;
      break;
    case Sfx::MenuMove:
      b.resize(0.08f);
      tone(0, 0.03f, 880, 0.5f, Osc::Square, hit, 0, 4000);
      peak = 0.3f;
      break;
    case Sfx::MenuOk:
      b.resize(0.5f);
      tone(0, 0.05f, 660, 0.5f, Osc::Square, hold, 0, 4000);
      tone(0.06f, 0.14f, 1320, 0.5f, Osc::Square, {0.001f, 0.1f, 0.2f, 0.1f}, 0, 4000);
      b.reverb(0.3f, 0.6f);
      peak = 0.45f;
      break;
    case Sfx::Pickup:
      b.resize(0.6f);
      for (int i = 0; i < 3; i++) tone(i * 0.055f, 0.09f, midiHz(76.0f + i * 5), 0.5f, Osc::Triangle, {0.001f, 0.08f, 0.2f, 0.08f});
      b.reverb(0.3f, 0.6f);
      peak = 0.55f;
      break;
    case Sfx::Eat:
      b.resize(0.7f);
      for (int i = 0; i < 4; i++) noise(i * 0.12f, 0.06f, 0.6f, 2200, 700, hit, 200, i + 3);
      tone(0.45f, 0.18f, 620, 0.4f, Osc::Triangle, hold, 7);
      peak = 0.5f;
      break;
    case Sfx::Door:
      b.resize(0.7f);
      noise(0, 0.32f, 0.7f, 1600, 700, {0.02f, 0.1f, 0.7f, 0.05f}, 120);
      tone(0, 0.3f, 95, 0.3f, Osc::Saw, hold, 5, 700);
      noise(0.33f, 0.08f, 1.0f, 900, 200, hit);
      tone(0.33f, 0.1f, 70, 0.9f, Osc::Sine, tail, -5);
      b.reverb(0.35f, 0.7f);
      peak = 0.55f;
      break;
    case Sfx::Denied:
      b.resize(0.4f);
      tone(0, 0.1f, 210, 0.5f, Osc::Square, hold, 0, 1800);
      tone(0.14f, 0.16f, 170, 0.5f, Osc::Square, hold, 0, 1800);
      peak = 0.5f;
      break;
    case Sfx::Knock:
      b.resize(0.8f);
      for (float t : {0.0f, 0.17f}) {
        noise(t, 0.03f, 0.7f, 2400, 600, hit);
        tone(t, 0.09f, 240, 1.0f, Osc::Sine, tail, -6);
        tone(t, 0.07f, 610, 0.35f, Osc::Triangle, hit);
      }
      b.reverb(0.45f, 0.8f);
      peak = 0.7f;
      break;
    case Sfx::Press:
      b.resize(1.0f);
      noise(0, 0.14f, 1.0f, 1100, 160, tail);
      tone(0, 0.25f, 62, 1.2f, Osc::Sine, {0.001f, 0.22f, 0, 0.05f}, -8);
      for (float f : {233.0f, 377.0f, 811.0f}) tone(0, 0.3f, f, 0.12f, Osc::Sine, tail);
      noise(0.3f, 0.35f, 0.25f, 5000, 2500, {0.05f, 0.2f, 0.2f, 0.1f}, 1800);
      b.reverb(0.4f, 1.0f);
      peak = 0.8f;
      break;
    case Sfx::Tick:
      b.resize(0.08f);
      tone(0, 0.02f, 2100, 0.5f, Osc::Square, hit, 0, 6000);
      peak = 0.3f;
      break;
    case Sfx::Disarmed: {
      b.resize(1.6f);
      static const float kDone[] = {69, 73, 76, 81};
      for (int i = 0; i < 4; i++) tone(i * 0.11f, 0.16f, midiHz(kDone[i]), 0.4f, Osc::Triangle, {0.002f, 0.12f, 0.3f, 0.2f});
      tone(0, 0.7f, 900, 0.3f, Osc::Saw, {0.01f, 0.6f, 0, 0.1f}, -36, 1800);
      b.reverb(0.5f, 1.2f);
      break;
    }
    case Sfx::Explosion:
      b.resize(3.0f);
      noise(0, 2.2f, 1.6f, 2400, 90, {0.002f, 1.4f, 0.1f, 0.6f});
      tone(0, 1.2f, 70, 1.4f, Osc::Sine, {0.002f, 1.0f, 0, 0.1f}, -18);
      b.drive(2.4f);
      b.reverb(0.5f, 2.0f);
      break;
    case Sfx::Radio: {
      b.resize(0.9f);
      Rng r(11);
      noise(0, 0.7f, 0.18f, 3200, 2600, hold, 700);
      for (int i = 0; i < 7; i++) {
        float t = 0.08f + i * 0.085f;
        tone(t, 0.06f, r.range(120, 190), 0.5f, Osc::Pulse, {0.01f, 0.03f, 0.5f, 0.02f}, r.range(-4, 4), r.range(700, 2200));
      }
      tone(0.75f, 0.05f, 1500, 0.3f, Osc::Square, hold, 0, 4000);
      b.drive(1.8f);
      peak = 0.45f;
      break;
    }
    case Sfx::Thud:
      b.resize(0.5f);
      noise(0, 0.1f, 0.9f, 600, 150, tail);
      tone(0, 0.14f, 80, 1.0f, Osc::Sine, tail, -8);
      noise(0.16f, 0.06f, 0.5f, 800, 200, hit, 0, 5);
      peak = 0.6f;
      break;
    case Sfx::Choke:
      b.resize(0.6f);
      noise(0, 0.4f, 0.6f, 1100, 500, {0.06f, 0.1f, 0.7f, 0.1f}, 250);
      tone(0.02f, 0.3f, 190, 0.3f, Osc::Pulse, {0.05f, 0.1f, 0.5f, 0.1f}, -4, 900);
      peak = 0.4f;
      break;
    case Sfx::Servo:
      b.resize(0.3f);
      tone(0, 0.2f, 320, 0.3f, Osc::Saw, hold, 1, 1300);
      peak = 0.15f;
      break;
    case Sfx::Box:
      b.resize(0.35f);
      noise(0, 0.08f, 0.7f, 1500, 500, hit);
      noise(0.1f, 0.14f, 0.8f, 1000, 300, tail, 0, 3);
      peak = 0.5f;
      break;
    case Sfx::GameOver: {
      b.resize(4.5f);
      for (float m : {38.0f, 45.0f, 50.0f, 53.0f, 56.0f}) {
        Voice s;
        s.wave = Osc::Saw;
        s.detune = 0.12f;
        s.vol = 0.3f;
        s.env = {0.02f, 2.5f, 0.1f, 1.2f};
        s.cutoff = 2600;
        s.cutoffEnd = 250;
        s.slide = -0.5f;
        b.note(0, 2.8f, midiHz(m), s, (uint32_t)m);
      }
      noise(0, 0.3f, 0.9f, 900, 100, tail);
      tone(0, 0.8f, 55, 1.2f, Osc::Sine, {0.002f, 0.7f, 0, 0.1f}, -5);
      b.reverb(0.6f, 2.4f);
      break;
    }
    default: break;
  }
  b.normalize(peak);
  b.crush(11);
  return b;
}

// -------------------------------------------------------------------- music
// A tiny sequencer: positions in beats, pitches in MIDI numbers.
struct Seq {
  SoundBuffer b;
  float spb;
  Seq(float bpm, int beats, float tailSeconds) : b(beats * 60.0f / bpm + tailSeconds), spb(60.0f / bpm) {}
  void note(float beat, float len, float midi, const Voice& v) {
    b.note(beat * spb, len * spb, midiHz(midi), v, (uint32_t)(beat * 31 + midi * 7 + 1));
  }
  void noise(float beat, float len, const Voice& v) { b.noise(beat * spb, len * spb, v, (uint32_t)(beat * 97 + 3)); }
};

Voice pad(float vol, float cut, float pan = 0) {
  Voice v;
  v.wave = Osc::Saw;
  v.detune = 0.14f;
  v.vol = vol;
  v.env = {0.7f, 0.5f, 0.8f, 1.3f};
  v.cutoff = cut * 0.7f;
  v.cutoffEnd = cut;
  v.vibrato = 0.08f;
  v.vibratoHz = 4.3f;
  v.pan = pan;
  return v;
}
Voice strings(float vol, float cut, float pan = 0) {
  Voice v = pad(vol, cut, pan);
  v.env = {0.03f, 0.12f, 0.65f, 0.16f};
  return v;
}
Voice bass(float vol, float cut) {
  Voice v;
  v.wave = Osc::Saw;
  v.vol = vol;
  v.env = {0.003f, 0.12f, 0.35f, 0.05f};
  v.cutoff = cut;
  v.cutoffEnd = cut * 0.35f;
  v.resonance = 0.35f;
  return v;
}
Voice bell(float vol, float pan) {
  Voice v;
  v.wave = Osc::Sine;
  v.vol = vol;
  v.env = {0.002f, 0.7f, 0.0f, 0.3f};
  v.pan = pan;
  return v;
}
Voice kick(float vol) {
  Voice v;
  v.wave = Osc::Sine;
  v.vol = vol;
  v.env = {0.001f, 0.16f, 0, 0.03f};
  v.slide = -26;
  return v;
}
Voice perc(float vol, float cut, float hp, float dec, float pan = 0) {
  Voice v;
  v.vol = vol;
  v.env = {0.001f, dec, 0, 0.02f};
  v.cutoff = cut;
  v.highpass = hp;
  v.pan = pan;
  return v;
}

SoundBuffer infiltration(bool caution) {
  // 16 bars, D aeolian with a flat second. Sparse: low pulse, distant metal, strings.
  const float bpm = caution ? 92.0f : 80.0f;
  Seq s(bpm, 64, 3.0f);
  const float roots[] = {38, 38, 34, 34, 31, 31, 33, 33};
  const float chords[8][4] = {{62, 65, 69, 74}, {62, 65, 69, 72}, {58, 62, 65, 70}, {58, 62, 65, 69},
                              {55, 58, 62, 67}, {55, 58, 62, 65}, {57, 61, 64, 69}, {57, 63, 64, 70}};
  for (int bar = 0; bar < 16; bar++) {
    int k = bar / 2;
    float t = bar * 4.0f;
    if (bar % 2 == 0)
      for (int i = 0; i < 4; i++) s.note(t, 7.4f, chords[k][i] - (i == 0 ? 12 : 0), pad(0.075f, caution ? 1300 : 950, -0.6f + 0.4f * i));
    Voice sub;
    sub.vol = 0.34f;
    sub.env = {0.02f, 0.3f, 0.7f, 0.3f};
    s.note(t, 2.6f, roots[k], sub);
    // muted bass pulse: long-short-short pattern
    const float pulse[] = {0, 1.5f, 2.0f, 3.0f, 3.5f};
    for (float p : pulse) s.note(t + p, 0.22f, roots[k] + (p == 3.5f ? 12 : 0), bass(0.20f, 620));
    if (caution)
      for (int i = 0; i < 8; i++) s.note(t + i * 0.5f + 0.25f, 0.15f, roots[k] + 12, bass(0.10f, 900));
    // ticking and metal
    for (int i = 0; i < 8; i++) s.noise(t + i * 0.5f, 0.1f, perc(i % 2 ? 0.035f : 0.06f, 9000, 5000, 0.03f, i % 2 ? 0.4f : -0.3f));
    s.note(t, 0.5f, 47, kick(0.55f));
    s.note(t + 2.5f, 0.5f, 47, kick(caution ? 0.45f : 0.25f));
    s.noise(t + 2, 0.4f, perc(0.16f, 1800, 300, 0.12f, 0.2f));
    if (bar % 4 == 3)
      for (float f : {67.3f, 74.6f, 81.1f}) s.note(t + 3, 2, f, bell(0.05f, 0.6f));
  }
  // wandering motif, answered an octave lower
  const float mel[][3] = {{8, 1.5f, 74}, {9.5f, 0.5f, 72}, {10, 2, 69}, {14, 1, 70}, {15, 3, 69}, {24, 1.5f, 75}, {25.5f, 0.5f, 74}, {26, 3, 70},
                          {40, 1.5f, 62}, {41.5f, 0.5f, 63}, {42, 2.5f, 58}, {48, 2, 69}, {50, 1, 67}, {51, 1, 65}, {52, 4, 64}, {57, 1, 70}, {58, 4, 69}};
  for (auto& m : mel) {
    Voice v = strings(0.085f, 1500, 0.15f);
    v.env = {0.12f, 0.2f, 0.8f, 0.4f};
    v.vibrato = 0.22f;
    s.note(m[0], m[1], m[2], v);
  }
  s.b.echo(s.spb * 0.75f, 0.35f, 0.28f);
  s.b.reverb(0.5f, 2.4f);
  s.b.foldLoop(64 * s.spb);
  s.b.normalize(0.72f);
  return s.b;
}

SoundBuffer alert() {
  // 150 BPM, E phrygian: relentless sixteenths, brass stabs, snare rolls.
  Seq s(150, 64, 1.5f);
  const float roots[] = {40, 40, 41, 41, 43, 43, 41, 39};
  for (int bar = 0; bar < 16; bar++) {
    float t = bar * 4.0f, r = roots[(bar / 2) % 8];
    const int pat[16] = {0, 0, 12, 0, 0, 10, 0, 12, 0, 0, 12, 0, 1, 0, 3, 1};
    for (int i = 0; i < 16; i++) s.note(t + i * 0.25f, 0.2f, r + pat[i], bass(i % 4 == 0 ? 0.34f : 0.24f, 1500));
    for (int i = 0; i < 4; i++) s.note(t + i, 0.4f, 50, kick(0.8f));
    for (float q : {1.0f, 3.0f}) {
      s.noise(t + q, 0.3f, perc(0.42f, 5200, 500, 0.11f));
      s.note(t + q, 0.2f, 55, kick(0.3f));
    }
    if (bar % 4 == 3)
      for (int i = 0; i < 8; i++) s.noise(t + 2 + i * 0.25f, 0.15f, perc(0.14f + 0.04f * i, 5200, 600, 0.06f));
    for (int i = 0; i < 16; i++) s.noise(t + i * 0.25f, 0.06f, perc(i % 2 ? 0.05f : 0.10f, 10000, 6000, 0.025f, i % 4 < 2 ? 0.3f : -0.3f));
    // stabs
    const float hits[] = {0, 0.75f, 1.5f, 2.75f};
    for (int h = 0; h < 4; h++) {
      if (bar % 2 == 1 && h > 1) break;
      for (float iv : {24.0f, 31.0f, 36.0f, 37.0f}) s.note(t + hits[h], 0.3f, r + iv, strings(0.085f, 3600, iv > 31 ? 0.35f : -0.35f));
    }
    // running string ostinato in the second half
    if (bar >= 8) {
      const float run[8] = {24, 25, 24, 31, 24, 25, 28, 27};
      for (int i = 0; i < 16; i++) s.note(t + i * 0.25f, 0.2f, r + run[i % 8] + 12, strings(0.055f, 3000, i % 2 ? 0.5f : -0.5f));
    }
  }
  const float lead[][3] = {{16, 1.5f, 76}, {17.5f, 0.5f, 77}, {18, 2, 76}, {20, 1, 74}, {21, 1, 72}, {22, 2, 71}, {24, 1.5f, 72}, {25.5f, 0.5f, 74},
                           {26, 2, 76}, {28, 4, 77}, {48, 1.5f, 83}, {49.5f, 0.5f, 84}, {50, 2, 83}, {52, 2, 79}, {54, 2, 77}, {56, 3, 76}, {60, 4, 75}};
  for (auto& m : lead) {
    Voice v = strings(0.13f, 3800, 0);
    v.wave = Osc::Pulse;
    v.vibrato = 0.25f;
    s.note(m[0], m[1] * 0.95f, m[2], v);
  }
  s.b.drive(1.25f);
  s.b.reverb(0.22f, 0.9f);
  s.b.foldLoop(64 * s.spb);
  s.b.normalize(0.8f);
  return s.b;
}

SoundBuffer evasion() {
  Seq s(116, 32, 2.0f);
  for (int bar = 0; bar < 8; bar++) {
    static const float kRoots[] = {40, 40, 41, 41, 38, 38, 39, 39};
    float t = bar * 4.0f, r = kRoots[bar];
    for (int i = 0; i < 8; i++) s.note(t + i * 0.5f, 0.3f, r + (i == 6 ? 1 : 0), bass(i % 2 ? 0.16f : 0.28f, 800));
    for (int i = 0; i < 16; i++) s.noise(t + i * 0.25f, 0.05f, perc(i % 4 == 0 ? 0.10f : 0.045f, 9000, 5200, 0.02f, i % 2 ? 0.45f : -0.45f));
    s.note(t, 0.4f, 48, kick(0.7f));
    s.note(t + 2.5f, 0.4f, 48, kick(0.5f));
    s.noise(t + 2, 0.3f, perc(0.20f, 2600, 400, 0.10f));
    // tremolo strings a semitone apart
    for (int i = 0; i < 16; i++) s.note(t + i * 0.25f, 0.15f, r + 36 + (i % 2), strings(0.055f, 2200, i % 2 ? 0.6f : -0.6f));
    if (bar % 2) s.note(t + 2, 1.8f, r + 29, pad(0.10f, 1500));
  }
  s.b.reverb(0.35f, 1.4f);
  s.b.foldLoop(32 * s.spb);
  s.b.normalize(0.74f);
  return s.b;
}

SoundBuffer title() {
  Seq s(66, 32, 4.0f);
  const float ch[4][5] = {{38, 57, 62, 65, 69}, {36, 55, 60, 64, 67}, {34, 53, 58, 62, 65}, {33, 52, 57, 61, 64}};
  for (int k = 0; k < 4; k++)
    for (int i = 0; i < 5; i++) s.note(k * 8.0f, 7.6f, ch[k][i], pad(i ? 0.085f : 0.2f, i ? 1500.0f : 500.0f, i ? -0.75f + 0.37f * i : 0));
  const float mel[][3] = {{2, 2, 69}, {4, 1, 72}, {5, 3, 74}, {10, 2, 72}, {12, 1, 67}, {13, 3, 71}, {18, 2, 70}, {20, 1, 69}, {21, 3, 65}, {26, 2, 64}, {28, 3.5f, 69}};
  for (auto& m : mel) {
    Voice v = strings(0.13f, 2200, 0.1f);
    v.env = {0.16f, 0.3f, 0.85f, 0.7f};
    v.vibrato = 0.28f;
    s.note(m[0], m[1], m[2], v);
  }
  for (int i = 0; i < 8; i++) s.note(i * 4.0f, 1, 43, kick(0.6f)), s.noise(i * 4.0f + 2.0f, 0.5f, perc(0.05f, 1500, 200, 0.2f));
  s.b.echo(s.spb * 0.5f, 0.3f, 0.2f);
  s.b.reverb(0.6f, 3.0f);
  s.b.foldLoop(32 * s.spb);
  s.b.normalize(0.75f);
  return s.b;
}

SoundBuffer codec() {
  Seq s(60, 16, 2.0f);
  for (int k = 0; k < 2; k++)
    for (float m : {45.0f, 52.0f, 57.0f + k * 1.0f}) s.note(k * 8.0f, 7.8f, m, pad(0.10f, 700, (m - 52) * 0.05f));
  for (int i = 0; i < 16; i++) s.note((float)i, 0.1f, 93, bell(i % 4 ? 0.02f : 0.045f, i % 2 ? 0.5f : -0.5f));
  s.b.reverb(0.5f, 2.0f);
  s.b.foldLoop(16 * s.spb);
  s.b.normalize(0.4f);
  return s.b;
}

SoundBuffer victory() {
  Seq s(76, 32, 3.0f);
  const float ch[4][4] = {{50, 57, 62, 66}, {47, 54, 59, 62}, {43, 55, 59, 62}, {45, 57, 61, 64}};
  for (int k = 0; k < 4; k++) {
    for (int i = 0; i < 4; i++) s.note(k * 8.0f, 7.7f, ch[k][i], pad(0.11f, 1900, -0.6f + 0.4f * i));
    for (int i = 0; i < 16; i++) s.note(k * 8.0f + i * 0.5f, 0.45f, ch[k][1 + (i % 3)] + 12, bell(0.07f, i % 2 ? 0.5f : -0.5f));
  }
  const float mel[][3] = {{0, 3, 74}, {3, 1, 73}, {4, 4, 69}, {8, 3, 71}, {11, 1, 69}, {12, 4, 66}, {16, 2, 67}, {18, 2, 69}, {20, 4, 71}, {24, 3, 73}, {27, 1, 71}, {28, 4, 69}};
  for (auto& m : mel) {
    Voice v = strings(0.15f, 2600, 0);
    v.env = {0.10f, 0.2f, 0.85f, 0.5f};
    v.vibrato = 0.25f;
    s.note(m[0], m[1], m[2], v);
  }
  s.b.reverb(0.5f, 2.4f);
  s.b.foldLoop(32 * s.spb);
  s.b.normalize(0.75f);
  return s.b;
}

SoundBuffer makeSong(Song id) {
  switch (id) {
    case Song::Title: return title();
    case Song::Codec: return codec();
    case Song::Infiltration: return infiltration(false);
    case Song::Caution: return infiltration(true);
    case Song::Evasion: return evasion();
    case Song::Alert: return alert();
    default: return victory();
  }
}

}  // namespace

void SoundBank::init(bool enabled) {
  player.init(enabled);
  if (!enabled) {
    sfx_.fill(-1);
    return;
  }
  std::vector<std::future<SoundBuffer>> songs;
  for (int i = 0; i < (int)Song::Count; i++) songs.push_back(std::async(std::launch::async, makeSong, (Song)i));
  for (int i = 0; i < (int)Sfx::Count; i++) sfx_[i] = player.addSound(makeSfx((Sfx)i));
  for (auto& f : songs) player.addMusic(f.get());
}

void SoundBank::playAt(Sfx s, Vector3 pos, Vector3 listener, float vol, float range, float pitch) {
  float d = Vector3Distance(pos, listener);
  if (d > range) return;
  float a = 1 - d / range;
  play(s, vol * a * a, clampf((pos.x - listener.x) / 12.0f, -0.8f, 0.8f), pitch);
}

void SoundBank::exportAll(const std::string& dir) {
  auto save = [&](const std::string& n, const SoundBuffer& b) {
    std::vector<unsigned char> w = b.toWav();
    SaveFileData((dir + "/" + n + ".wav").c_str(), w.data(), (int)w.size());
    TraceLog(LOG_INFO, "AUDIO %s: %.2fs peak %.2f rms %.3f", n.c_str(), b.seconds(), b.peak(), b.rms());
  };
  for (int i = 0; i < (int)Sfx::Count; i++) save("sfx_" + std::to_string(i), makeSfx((Sfx)i));
  for (int i = 0; i < (int)Song::Count; i++) save("song_" + std::to_string(i), makeSong((Song)i));
}
