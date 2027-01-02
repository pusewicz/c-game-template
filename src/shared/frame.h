#pragma once

#include "base/pool.h"
#include "base/slice.h"
#include "base/types.h"
#include "shared/input.h"

enum {
  MAX_SOUNDS = 32,
  MAX_LOOPS = 8
};

typedef enum SoundGroup : u8 {
  SOUND_EFFECTS,
  SOUND_MUSIC,
  SOUND_INTERFACE,
  SOUND_GROUP_COUNT,
} SoundGroup;

typedef struct {
  int sound;
  SoundGroup group;
  f32 gain;
  f32 pan;
  f32 pitch;
} SoundRequest;

DEFINE_ID(LoopId);

typedef struct {
  LoopId id;
  SoundRequest request;
} LoopRequest;

DEFINE_SLICE(SoundRequests, SoundRequest const);
DEFINE_SLICE(LoopRequests, LoopRequest const);

typedef struct {
  int sound_count;
  SoundRequest sounds[MAX_SOUNDS];
  int loop_count;
  LoopRequest loops[MAX_LOOPS];
  bool paused;
  bool quit;
  bool capturing;
  Action capture;
} Frame;

[[nodiscard]] SoundRequest sound_request(int sound, SoundGroup group);
void frame_clear(Frame *frame);
void frame_sound(Frame *frame, SoundRequest request);
void frame_loop(Frame *frame, LoopId id, SoundRequest request);
