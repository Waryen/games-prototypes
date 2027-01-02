// Software synthesizer (offline, 22 kHz like many PSX samples) and playback.
#pragma once

#include <string>
#include <vector>

#include "eng/math.hpp"

namespace eng {

constexpr int kSampleRate = 22050;

enum class Osc { Sine, Triangle, Saw, Square, Pulse, Noise };

struct Env {  // seconds, sustain level 0..1
  float a = 0.005f, d = 0.05f, s = 0.6f, r = 0.08f;
};

struct Voice {
  Osc wave = Osc::Sine;
  Env env;
  float vol = 0.3f;
  float pan = 0;           // -1..1
  float slide = 0;         // semitones reached at the end of the note
  float vibrato = 0;       // semitones
  float vibratoHz = 5;
  float detune = 0;        // adds a second oscillator, in semitones
  float cutoff = 0;        // low-pass in Hz, 0 = open
  float cutoffEnd = 0;     // cutoff at the end of the note (0 = same)
  float resonance = 0;     // 0..0.95
  float highpass = 0;
};

class SoundBuffer {
 public:
  std::vector<float> l, r;
  explicit SoundBuffer(float seconds = 1.0f) { resize(seconds); }
  void resize(float seconds);
  float seconds() const { return (float)l.size() / kSampleRate; }

  void note(float t, float dur, float hz, const Voice& v, uint32_t seed = 1);
  void noise(float t, float dur, Voice v, uint32_t seed = 1);
  void mix(const SoundBuffer& o, float t, float gain = 1, float pan = 0);
  void echo(float delay, float feedback, float amount);
  void reverb(float amount, float decay);
  void drive(float amount);          // soft clipping
  void crush(int bits);              // quantization grain
  void normalize(float peak = 0.9f);
  // Adds everything after `seconds` back at the start, then truncates: seamless loop with tails.
  void foldLoop(float seconds);
  float peak() const;
  float rms() const;
  std::vector<unsigned char> toWav() const;
};

inline float midiHz(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }

class AudioPlayer {
 public:
  void init(bool enabled);
  void shutdown();
  int addSound(const SoundBuffer& b);
  int addMusic(const SoundBuffer& b);  // looping
  void play(int sound, float volume = 1, float pan = 0, float pitch = 1);
  void music(int track, float fadeSeconds = 0.4f);  // -1 = silence
  void musicVolume(float v) { musicVol_ = v; }
  void update(float dt);
  void setMuted(bool m);
  bool muted() const { return muted_; }
  int currentTrack() const { return cur_; }

 private:
  static constexpr int kPoly = 3;
  struct Clip {
    Sound voices[kPoly]{};
    int next = 0;
  };
  struct Track {
    Music music{};
    std::vector<unsigned char> wav;
    float vol = 0;
  };
  std::vector<Clip> clips_;
  std::vector<Track> tracks_;
  bool ready_ = false, muted_ = false;
  int cur_ = -1;
  float fade_ = 0.4f, musicVol_ = 0.7f;
};

}  // namespace eng
