#pragma once

#include <SDL3/SDL.h>

#include "base/bytes.h"
#include "base/types.h"
#include "engine/audio/miniaudio.h"
#include "shared/frame.h"

constexpr int SAMPLE_RATE = 48000;

enum {
  VOICE_COUNT = 32,
  LOOP_COUNT = MAX_LOOPS * 2,
  FADE_FRAMES = SAMPLE_RATE / 20,
  SMOOTH_FRAMES = SAMPLE_RATE / 100,
};

constexpr f32 LIMITER_CEILING = 0.9f;

typedef struct {
  f32 left;
  f32 right;
} Stereo;

typedef struct {
  usize count;
  Stereo *frames COUNTED_BY(count);
} Clip;

typedef struct {
  ma_sound sound;
  ma_audio_buffer_ref source;
  bool active;
  bool ending;
  Loop_Id loop;
  u64 started;
} Voice;

typedef struct CAPABILITY("audio stream") {
  SDL_AudioStream *stream;
} Audio_Output;

typedef struct {
  bool system;
  Audio_Output output;
  ma_engine engine;
  ma_resource_manager resources;
  bool resources_ready;
  bool engine_ready;
  int group_count;
  ma_sound_group groups[SOUND_GROUP_COUNT];
  bool paused[SOUND_GROUP_COUNT];
  int clip_count;
  Clip *clips COUNTED_BY(clip_count);
  Voice voices[VOICE_COUNT];
  Voice loops[LOOP_COUNT];
  u64 play_count;
  f32 limiter_gain;
} Audio;

typedef struct {
  f32 master;
  f32 groups[SOUND_GROUP_COUNT];
} Audio_Volumes;

[[nodiscard]] bool audio_init(Audio *audio, ma_allocation_callbacks const *allocations);
[[nodiscard]] bool audio_open_output(Audio *audio);
void audio_destroy(Audio *audio);
[[nodiscard]] bool audio_set_sounds(Audio *audio, Byte_Files files);
void audio_update(Audio *audio, Sound_Requests sounds, Loop_Requests loops);
void audio_set_volume(Audio *audio, Audio_Volumes volumes);
void audio_set_paused(Audio *audio, bool const paused[SOUND_GROUP_COUNT]);
void audio_set_output_active(Audio *audio, bool active);
void audio_render(Audio *audio, int count, Stereo output[]);
[[nodiscard]] bool audio_decode(Bytes file, Clip *clip);
