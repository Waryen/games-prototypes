#include "engine/engine.hpp"

#include <cmath>
#include <cstring>
#include <vector>

namespace eng {

static void writeU16(std::vector<unsigned char>& o, unsigned v) {
  o.push_back((unsigned char)(v & 255));
  o.push_back((unsigned char)((v >> 8) & 255));
}
static void writeU32(std::vector<unsigned char>& o, unsigned v) {
  o.push_back((unsigned char)(v & 255));
  o.push_back((unsigned char)((v >> 8) & 255));
  o.push_back((unsigned char)((v >> 16) & 255));
  o.push_back((unsigned char)((v >> 24) & 255));
}

static std::vector<unsigned char> encodeWav(const std::vector<short>& samples, int rate) {
  std::vector<unsigned char> o;
  int dataBytes = (int)samples.size() * 2;
  o.insert(o.end(), {'R', 'I', 'F', 'F'});
  writeU32(o, 36 + dataBytes);
  o.insert(o.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
  writeU32(o, 16);
  writeU16(o, 1);
  writeU16(o, 1);
  writeU32(o, rate);
  writeU32(o, rate * 2);
  writeU16(o, 2);
  writeU16(o, 16);
  o.insert(o.end(), {'d', 'a', 't', 'a'});
  writeU32(o, dataBytes);
  for (short s : samples) writeU16(o, (unsigned short)s);
  return o;
}

static Sound soundFromSamples(const std::vector<short>& samples, int rate = 22050) {
  auto wav = encodeWav(samples, rate);
  Wave w = LoadWaveFromMemory(".wav", wav.data(), (int)wav.size());
  Sound s = LoadSoundFromWave(w);
  UnloadWave(w);
  return s;
}

static float env(int i, int n, float attack, float release) {
  float t = (float)i / (float)n;
  float a = attack <= 0 ? 1.0f : clampf(t / attack, 0, 1);
  float r = release <= 0 ? 1.0f : clampf((1.0f - t) / release, 0, 1);
  return a * r;
}

static std::vector<short> tone(float freq, float dur, float gain, int wave, float slide = 0) {
  int rate = 22050;
  int n = (int)(dur * rate);
  std::vector<short> s(n);
  float phase = 0;
  for (int i = 0; i < n; i++) {
    float f = freq + slide * ((float)i / n);
    phase += f / rate;
    float x = 0;
    float p = phase - std::floor(phase);
    if (wave == 0) x = std::sin(p * TAU_F);
    else if (wave == 1) x = p < 0.5f ? 1.0f : -1.0f;
    else if (wave == 2) x = p * 2.0f - 1.0f;
    else x = std::fabs(p * 2.0f - 1.0f) * 2.0f - 1.0f;
    float e = env(i, n, 0.02f, 0.35f);
    s[i] = (short)clampf(x * gain * e * 32767.0f, -32767, 32767);
  }
  return s;
}

static std::vector<short> noiseBurst(float dur, float gain, unsigned seed, float lp = 0.25f) {
  int rate = 22050;
  int n = (int)(dur * rate);
  std::vector<short> s(n);
  unsigned st = seed;
  float acc = 0;
  for (int i = 0; i < n; i++) {
    st = st * 1664525u + 1013904223u;
    float w = ((st >> 8) / 16777215.0f) * 2.0f - 1.0f;
    acc = acc + lp * (w - acc);
    float e = env(i, n, 0.01f, 0.55f);
    s[i] = (short)clampf(acc * gain * e * 32767.0f, -32767, 32767);
  }
  return s;
}

static void mixInto(std::vector<short>& dst, const std::vector<short>& src, int offset, float gain = 1.0f) {
  if ((int)dst.size() < offset + (int)src.size()) dst.resize(offset + src.size(), 0);
  for (int i = 0; i < (int)src.size(); i++) {
    int v = dst[offset + i] + (int)(src[i] * gain);
    dst[offset + i] = (short)clampf((float)v, -32767, 32767);
  }
}

static std::vector<short> makeMusic(MusicTrack track) {
  int rate = 22050;
  float dur = 8.0f;
  int n = (int)(dur * rate);
  std::vector<short> s(n, 0);
  float bpm = 92;
  if (track == MusicTrack::Caution) bpm = 108;
  if (track == MusicTrack::Alert) bpm = 138;
  if (track == MusicTrack::Evasion) bpm = 120;
  float beat = 60.0f / bpm;

  auto addNote = [&](float t, float freq, float nd, float g, int wave) {
    mixInto(s, tone(freq, nd, g, wave), (int)(t * rate));
  };

  // Bass pulse
  for (float t = 0; t < dur; t += beat) {
    float f = (track == MusicTrack::Alert) ? 55.0f : 46.0f;
    addNote(t, f, beat * 0.45f, 0.22f, 1);
    addNote(t + beat * 0.5f, f * 1.5f, beat * 0.2f, 0.08f, 2);
  }
  // Pad
  for (int i = 0; i < n; i++) {
    float t = (float)i / rate;
    float pad = std::sin(t * TAU_F * 82.5f) * 0.05f + std::sin(t * TAU_F * 110.0f) * 0.03f;
    if (track == MusicTrack::Alert) pad += std::sin(t * TAU_F * 164.0f) * 0.04f;
    s[i] = (short)clampf(s[i] + pad * 32767.0f, -32767, 32767);
  }
  // Motif
  const float motifInf[] = {196, 0, 233, 0, 174, 0, 146, 0};
  const float motifAlt[] = {220, 261, 196, 174, 220, 246, 196, 164};
  const float motifAlr[] = {311, 0, 311, 349, 311, 0, 277, 246};
  const float* motif = motifInf;
  if (track == MusicTrack::Caution || track == MusicTrack::Evasion) motif = motifAlt;
  if (track == MusicTrack::Alert) motif = motifAlr;
  for (int i = 0; i < 16; i++) {
    float f = motif[i % 8];
    if (f > 1) addNote(i * beat * 0.5f, f, beat * 0.35f, track == MusicTrack::Alert ? 0.10f : 0.06f, 1);
  }
  // Hats
  unsigned seed = 99 + (unsigned)track * 13;
  for (float t = 0; t < dur; t += beat * 0.5f) {
    mixInto(s, noiseBurst(0.04f, track == MusicTrack::Alert ? 0.10f : 0.05f, seed++, 0.6f), (int)(t * rate));
  }
  return s;
}

void Audio::init() {
  InitAudioDevice();
  ready_ = IsAudioDeviceReady();
  if (!ready_) return;
  sfx_[(int)Sfx::Footstep] = soundFromSamples(noiseBurst(0.07f, 0.18f, 1, 0.18f));
  sfx_[(int)Sfx::FootstepMetal] = soundFromSamples(noiseBurst(0.08f, 0.22f, 2, 0.45f));
  sfx_[(int)Sfx::FootstepCrouch] = soundFromSamples(noiseBurst(0.05f, 0.10f, 3, 0.16f));
  {
    auto g = noiseBurst(0.16f, 0.55f, 4, 0.5f);
    mixInto(g, tone(140, 0.12f, 0.28f, 2, -80), 0);
    sfx_[(int)Sfx::Gunshot] = soundFromSamples(g);
  }
  {
    auto g = noiseBurst(0.08f, 0.18f, 5, 0.3f);
    mixInto(g, tone(220, 0.06f, 0.08f, 1), 0);
    sfx_[(int)Sfx::GunshotSuppressed] = soundFromSamples(g);
  }
  sfx_[(int)Sfx::Hit] = soundFromSamples(tone(220, 0.08f, 0.22f, 1, -80));
  {
    auto a = tone(880, 0.09f, 0.22f, 1);
    mixInto(a, tone(1174, 0.12f, 0.22f, 1), 2000);
    sfx_[(int)Sfx::Alert] = soundFromSamples(a);
  }
  sfx_[(int)Sfx::Suspicious] = soundFromSamples(tone(620, 0.10f, 0.16f, 3));
  sfx_[(int)Sfx::Codec] = soundFromSamples(tone(980, 0.05f, 0.14f, 1));
  {
    auto c = tone(520, 0.08f, 0.16f, 1);
    mixInto(c, tone(780, 0.10f, 0.14f, 1), 1600);
    sfx_[(int)Sfx::Confirm] = soundFromSamples(c);
  }
  sfx_[(int)Sfx::Pickup] = soundFromSamples(tone(660, 0.08f, 0.16f, 3));
  sfx_[(int)Sfx::Disarm] = soundFromSamples(tone(1200, 0.04f, 0.12f, 1));
  {
    auto e = noiseBurst(0.55f, 0.6f, 8, 0.12f);
    mixInto(e, tone(70, 0.5f, 0.3f, 2, -40), 0);
    sfx_[(int)Sfx::Explosion] = soundFromSamples(e);
  }
  sfx_[(int)Sfx::Knock] = soundFromSamples(noiseBurst(0.09f, 0.28f, 9, 0.2f));
  sfx_[(int)Sfx::Empty] = soundFromSamples(tone(180, 0.05f, 0.12f, 1));
  sfx_[(int)Sfx::Reload] = soundFromSamples(tone(340, 0.07f, 0.12f, 1));
  {
    auto ring = tone(740, 0.12f, 0.16f, 1);
    mixInto(ring, tone(980, 0.12f, 0.14f, 1), 2800);
    mixInto(ring, tone(740, 0.12f, 0.16f, 1), 6200);
    sfx_[(int)Sfx::CodecRing] = soundFromSamples(ring);
  }
  sfx_[(int)Sfx::Yawn] = soundFromSamples(tone(180, 0.28f, 0.08f, 3, -40));
  {
    auto sting = tone(620, 0.08f, 0.22f, 1);
    mixInto(sting, tone(930, 0.10f, 0.22f, 1), 1800);
    mixInto(sting, tone(1240, 0.16f, 0.20f, 1), 4000);
    sfx_[(int)Sfx::Alert] = soundFromSamples(sting);
  }

  for (int i = 1; i <= (int)MusicTrack::Evasion; i++) {
    musicWav_[i] = encodeWav(makeMusic((MusicTrack)i), 22050);
    music_[i] = LoadMusicStreamFromMemory(".wav", musicWav_[i].data(), (int)musicWav_[i].size());
    music_[i].looping = true;
    musicLoaded_[i] = true;
  }
}

void Audio::shutdown() {
  if (!ready_) return;
  setMusic(MusicTrack::None);
  for (int i = 0; i <= (int)Sfx::Yawn; i++) UnloadSound(sfx_[i]);
  for (int i = 1; i <= (int)MusicTrack::Evasion; i++)
    if (musicLoaded_[i]) UnloadMusicStream(music_[i]);
  CloseAudioDevice();
  ready_ = false;
}

void Audio::play(Sfx s, float volume) {
  if (!ready_ || muted_) return;
  SetSoundVolume(sfx_[(int)s], volume);
  PlaySound(sfx_[(int)s]);
}

void Audio::setMusic(MusicTrack track) {
  if (!ready_) return;
  if (current_ != MusicTrack::None && musicLoaded_[(int)current_]) StopMusicStream(music_[(int)current_]);
  current_ = track;
  if (track != MusicTrack::None && musicLoaded_[(int)track] && !muted_) {
    SetMusicVolume(music_[(int)track], 0.38f);
    PlayMusicStream(music_[(int)track]);
  }
}

void Audio::update() {
  if (!ready_ || muted_) return;
  if (current_ != MusicTrack::None && musicLoaded_[(int)current_]) UpdateMusicStream(music_[(int)current_]);
}

void Audio::setMuted(bool muted) {
  muted_ = muted;
  if (!ready_) return;
  SetMasterVolume(muted ? 0.0f : 1.0f);
  if (muted && current_ != MusicTrack::None) StopMusicStream(music_[(int)current_]);
  if (!muted && current_ != MusicTrack::None) PlayMusicStream(music_[(int)current_]);
}

}  // namespace eng
