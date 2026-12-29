#pragma once

#include "base/pool.h"
#include "base/slice.h"
#include "base/types.h"
#include "shared/input.h"
#include "shared/picture.h"

enum {
  MAX_SOUNDS = 32,
  MAX_LOOPS = 8
};

typedef enum Sound_Group : u8 {
  SOUND_EFFECTS,
  SOUND_MUSIC,
  SOUND_INTERFACE,
  SOUND_GROUP_COUNT,
} Sound_Group;

typedef struct {
  int sound;
  Sound_Group group;
  f32 gain;
  f32 pan;
  f32 pitch;
} Sound_Request;

DEFINE_ID(Loop_Id);

typedef struct {
  Loop_Id id;
  Sound_Request request;
} Loop_Request;

DEFINE_SLICE(Sound_Requests, Sound_Request const);
DEFINE_SLICE(Loop_Requests, Loop_Request const);

typedef struct {
  Picture picture;
  int sound_count;
  Sound_Request sounds[MAX_SOUNDS];
  int loop_count;
  Loop_Request loops[MAX_LOOPS];
  bool paused;
  bool quit;
  bool capturing;
  Action capture;
} Frame;

[[nodiscard]] Sound_Request sound_request(int sound, Sound_Group group);
void frame_clear(Frame *frame, Picture_Layout layout);
void frame_sound(Frame *frame, Sound_Request request);
void frame_loop(Frame *frame, Loop_Id id, Sound_Request request);
