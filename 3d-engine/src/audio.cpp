#include "eng/audio.hpp"

#include <algorithm>
#include <cstring>

namespace eng {
namespace {

struct Filter {  // Chamberlin state-variable filter
  float lo = 0, band = 0;
  float run(float x, float hz, float res) {
    float f = 2.0f * std::sin(kPi * std::min(hz, kSampleRate * 0.16f) / kSampleRate);
    float q = 1.0f - clampf(res, 0, 0.95f);
    lo += f * band;
    float hi = x - lo - q * band;
    band += f * hi;
    return lo;
  }
};

float osc(Osc w, float ph) {
  ph -= std::floor(ph);
  switch (w) {
    case Osc::Sine: return std::sin(ph * kTau);
    case Osc::Triangle: return 4.0f * std::fabs(ph - 0.5f) - 1.0f;
    case Osc::Saw: return 2.0f * ph - 1.0f;
    case Osc::Square: return ph < 0.5f ? 0.8f : -0.8f;
    case Osc::Pulse: return ph < 0.22f ? 1.0f : -0.3f;
    default: return 0;
  }
}

float envelope(const Env& e, float t, float dur) {
  float v = t < e.a ? t / e.a : t < e.a + e.d ? mixf(1, e.s, (t - e.a) / e.d) : e.s;
  if (t > dur) v *= std::max(0.0f, 1.0f - (t - dur) / std::max(e.r, 0.001f));
  return v;
}

}  // namespace

void SoundBuffer::resize(float s) {
  l.resize((size_t)(s * kSampleRate), 0.0f);
  r.resize((size_t)(s * kSampleRate), 0.0f);
}

void SoundBuffer::note(float t, float dur, float hz, const Voice& v, uint32_t seed) {
  int start = (int)(t * kSampleRate), n = (int)((dur + v.env.r) * kSampleRate);
  Rng rng(seed * 7919u + 13u);
  float ph = rng.unit(), ph2 = rng.unit(), hpState = 0, hpIn = 0;
  Filter f;
  float gl = v.vol * std::sqrt(0.5f * (1 - v.pan)), gr = v.vol * std::sqrt(0.5f * (1 + v.pan));
  float hpK = v.highpass > 0 ? std::exp(-kTau * v.highpass / kSampleRate) : 0;
  for (int i = 0; i < n; i++) {
    int k = start + i;
    if (k < 0) continue;
    if (k >= (int)l.size()) break;
    float tt = (float)i / kSampleRate, u = (float)i / n;
    float s;
    if (v.wave == Osc::Noise) s = rng.unit() * 2 - 1;
    else {
      float semi = v.slide * u + (v.vibrato ? v.vibrato * std::sin(tt * kTau * v.vibratoHz) * saturate(tt * 3) : 0);
      float h = semi != 0 ? hz * std::pow(2.0f, semi / 12.0f) : hz;
      ph += h / kSampleRate;
      s = osc(v.wave, ph);
      if (v.detune) {
        ph2 += h * std::pow(2.0f, v.detune / 12.0f) / kSampleRate;
        s = (s + osc(v.wave, ph2)) * 0.6f;
      }
    }
    if (v.cutoff > 0) s = f.run(s, v.cutoffEnd > 0 ? mixf(v.cutoff, v.cutoffEnd, u) : v.cutoff, v.resonance);
    if (v.highpass > 0) {
      hpState = hpK * (hpState + s - hpIn);
      hpIn = s;
      s = hpState;
    }
    s *= envelope(v.env, tt, dur);
    l[k] += s * gl;
    r[k] += s * gr;
  }
}

void SoundBuffer::noise(float t, float dur, Voice v, uint32_t seed) {
  v.wave = Osc::Noise;
  note(t, dur, 0, v, seed);
}

void SoundBuffer::mix(const SoundBuffer& o, float t, float g, float pan) {
  int start = (int)(t * kSampleRate);
  float gl = g * std::min(1.0f, 1 - pan), gr = g * std::min(1.0f, 1 + pan);
  for (size_t i = 0; i < o.l.size() && start + i < l.size(); i++) {
    l[start + i] += o.l[i] * gl;
    r[start + i] += o.r[i] * gr;
  }
}

void SoundBuffer::echo(float delay, float fb, float amount) {
  int d = (int)(delay * kSampleRate);
  std::vector<float> wl = l, wr = r;
  for (size_t i = d; i < l.size(); i++) {  // ping-pong
    wl[i] += wr[i - d] * fb;
    wr[i] += wl[i - d] * fb;
    l[i] += wr[i - d] * amount;
    r[i] += wl[i - d] * amount;
  }
}

void SoundBuffer::reverb(float amount, float decay) {
  // Schroeder: four combs and two all-passes per channel.
  const float comb[4] = {0.0297f, 0.0371f, 0.0411f, 0.0437f}, ap[2] = {0.005f, 0.0017f};
  for (int ch = 0; ch < 2; ch++) {
    std::vector<float>& x = ch ? r : l;
    std::vector<float> wet(x.size(), 0.0f);
    for (float c : comb) {
      int d = (int)((c + ch * 0.0011f) * kSampleRate);
      float g = std::pow(0.001f, c / decay), lp = 0;
      std::vector<float> line(d, 0.0f);
      for (size_t i = 0; i < x.size(); i++) {
        float o = line[i % d];
        lp = mixf(o, lp, 0.35f);
        line[i % d] = x[i] + lp * g;
        wet[i] += o * 0.25f;
      }
    }
    for (float a : ap) {
      int d = (int)(a * kSampleRate);
      std::vector<float> line(d, 0.0f);
      for (float& w : wet) {
        size_t i = &w - wet.data();
        float o = line[i % d], in = w;
        w = o - 0.7f * in;
        line[i % d] = in + 0.7f * w;
      }
    }
    for (size_t i = 0; i < x.size(); i++) x[i] += wet[i] * amount;
  }
}

void SoundBuffer::drive(float a) {
  for (auto* c : {&l, &r})
    for (float& s : *c) s = std::tanh(s * a);
}
void SoundBuffer::crush(int bits) {
  float q = (float)(1 << (bits - 1));
  for (auto* c : {&l, &r})
    for (float& s : *c) s = std::round(s * q) / q;
}
float SoundBuffer::peak() const {
  float p = 0;
  for (auto* c : {&l, &r})
    for (float s : *c) p = std::max(p, std::fabs(s));
  return p;
}
float SoundBuffer::rms() const {
  double s = 0;
  for (float v : l) s += v * v;
  return l.empty() ? 0 : (float)std::sqrt(s / l.size());
}
void SoundBuffer::normalize(float target) {
  float p = peak();
  if (p < 1e-5f) return;
  for (auto* c : {&l, &r})
    for (float& s : *c) s *= target / p;
}
void SoundBuffer::foldLoop(float seconds) {
  size_t n = (size_t)(seconds * kSampleRate);
  for (auto* c : {&l, &r}) {
    for (size_t i = n; i < c->size(); i++) (*c)[i - n] += (*c)[i];
    c->resize(n);
  }
}

std::vector<unsigned char> SoundBuffer::toWav() const {
  uint32_t data = (uint32_t)l.size() * 4;
  std::vector<unsigned char> w(44 + data);
  auto p32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) w[o + i] = (unsigned char)(v >> (8 * i)); };
  auto p16 = [&](int o, uint32_t v) { for (int i = 0; i < 2; i++) w[o + i] = (unsigned char)(v >> (8 * i)); };
  std::memcpy(&w[0], "RIFF", 4);
  p32(4, 36 + data);
  std::memcpy(&w[8], "WAVEfmt ", 8);
  p32(16, 16);
  p16(20, 1);
  p16(22, 2);
  p32(24, kSampleRate);
  p32(28, kSampleRate * 4);
  p16(32, 4);
  p16(34, 16);
  std::memcpy(&w[36], "data", 4);
  p32(40, data);
  for (size_t i = 0; i < l.size(); i++) {
    p16(44 + (int)i * 4, (uint16_t)(int16_t)(clampf(l[i], -1, 1) * 32767));
    p16(46 + (int)i * 4, (uint16_t)(int16_t)(clampf(r[i], -1, 1) * 32767));
  }
  return w;
}

void AudioPlayer::init(bool enabled) {
  if (!enabled) return;
  InitAudioDevice();
  ready_ = IsAudioDeviceReady();
}

void AudioPlayer::shutdown() {
  if (!ready_) return;
  for (Clip& c : clips_) {
    for (int i = 1; i < kPoly; i++) UnloadSoundAlias(c.voices[i]);
    UnloadSound(c.voices[0]);
  }
  for (Track& t : tracks_) UnloadMusicStream(t.music);
  CloseAudioDevice();
  ready_ = false;
}

int AudioPlayer::addSound(const SoundBuffer& b) {
  Clip c;
  if (ready_) {
    std::vector<unsigned char> wav = b.toWav();
    Wave w = LoadWaveFromMemory(".wav", wav.data(), (int)wav.size());
    c.voices[0] = LoadSoundFromWave(w);
    for (int i = 1; i < kPoly; i++) c.voices[i] = LoadSoundAlias(c.voices[0]);
    UnloadWave(w);
  }
  clips_.push_back(c);
  return (int)clips_.size() - 1;
}

int AudioPlayer::addMusic(const SoundBuffer& b) {
  tracks_.emplace_back();
  Track& t = tracks_.back();
  if (ready_) {
    t.wav = b.toWav();  // the stream reads from this memory: it must outlive the music
    t.music = LoadMusicStreamFromMemory(".wav", t.wav.data(), (int)t.wav.size());
    t.music.looping = true;
  }
  return (int)tracks_.size() - 1;
}

void AudioPlayer::play(int id, float vol, float pan, float pitch) {
  if (!ready_ || muted_ || id < 0 || id >= (int)clips_.size() || vol < 0.01f) return;
  Clip& c = clips_[id];
  Sound& s = c.voices[c.next];
  c.next = (c.next + 1) % kPoly;
  SetSoundVolume(s, clampf(vol, 0, 1));
  SetSoundPan(s, clampf(pan, -1, 1));
  SetSoundPitch(s, pitch);
  PlaySound(s);
}

void AudioPlayer::music(int track, float fade) {
  if (track == cur_) return;
  cur_ = track;
  fade_ = std::max(fade, 0.01f);
  if (ready_ && track >= 0) {
    StopMusicStream(tracks_[track].music);
    PlayMusicStream(tracks_[track].music);
  }
}

void AudioPlayer::update(float dt) {
  if (!ready_) return;
  for (int i = 0; i < (int)tracks_.size(); i++) {
    Track& t = tracks_[i];
    t.vol = approach(t.vol, i == cur_ ? 1.0f : 0.0f, dt / fade_);
    if (t.vol <= 0 && i != cur_) {
      if (IsMusicStreamPlaying(t.music)) StopMusicStream(t.music);
      continue;
    }
    SetMusicVolume(t.music, muted_ ? 0 : t.vol * musicVol_);
    UpdateMusicStream(t.music);
  }
}

void AudioPlayer::setMuted(bool m) { muted_ = m; }

}  // namespace eng
