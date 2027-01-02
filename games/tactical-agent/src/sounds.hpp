// Sound effects and original music, synthesized at start-up.
#pragma once

#include <array>
#include <string>

#include "eng/engine.hpp"

enum class Sfx {
  StepSoft, StepMetal, StepCrawl, Shot, ShotSilenced, Rifle, Empty, Ricochet, Flesh, Hurt, Alert, Suspicious, Ring, Blip, CodecOn,
  CodecOff, MenuMove, MenuOk, Pickup, Eat, Door, Denied, Knock, Press, Tick, Disarmed, Explosion, Radio, Thud, Choke, Servo, Box,
  GameOver, Count
};
enum class Song { None = -1, Title = 0, Codec, Infiltration, Caution, Evasion, Alert, Victory, Count };

class SoundBank {
 public:
  void init(bool enabled);
  void shutdown() { player.shutdown(); }
  void play(Sfx s, float vol = 1, float pan = 0, float pitch = 1) { player.play(sfx_[(int)s], vol, pan, pitch); }
  // Attenuated and panned relative to the listener.
  void playAt(Sfx s, Vector3 pos, Vector3 listener, float vol = 1, float range = 18, float pitch = 1);
  void music(Song s, float fade = 0.5f) { player.music((int)s, fade); }
  // Writes every sound as a WAV file (debugging aid).
  static void exportAll(const std::string& dir);

  eng::AudioPlayer player;

 private:
  std::array<int, (int)Sfx::Count> sfx_{};
};
