// raylib's audio module for iOS, unmodified: miniaudio needs Objective-C there. Two things
// are added around it: a playback-only audio session, and suspension in the background.
#include "raylib.h"
#include "config.h"

// Same settings as raudio.c, which finds miniaudio already included.
#define MA_MALLOC RL_MALLOC
#define MA_FREE RL_FREE
#define MA_NO_JACK
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_MP3
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MA_COINIT_VALUE 2
#define MINIAUDIO_IMPLEMENTATION
#include "external/miniaudio.h"

// By default miniaudio asks for a play-and-record session. A game only plays, obeys the
// silent switch and lets the player's own music continue.
static ma_result contextInit(const ma_backend* backends, ma_uint32 count, const ma_context_config* config, ma_context* context) {
  ma_context_config c = *config;
  c.coreaudio.sessionCategory = ma_ios_session_category_ambient;
  return ma_context_init(backends, count, &c, context);
}
#define ma_context_init contextInit
#include "raudio.c"

#include "ios_app.h"

void iosAudioSuspend(void) {
  if (AUDIO.System.isReady && ma_device_is_started(&AUDIO.System.device)) ma_device_stop(&AUDIO.System.device);
}

void iosAudioResume(void) {
  if (!AUDIO.System.isReady || ma_device_is_started(&AUDIO.System.device)) return;
  [[AVAudioSession sharedInstance] setActive:YES error:nil];
  ma_device_start(&AUDIO.System.device);
}
