#pragma once

#include <SDL3/SDL.h>

#include "base/bytes.h"
#include "base/types.h"
#include "base/vector.h"

typedef struct {
  f32 left;
  f32 right;
} Wave_Frame;

DEFINE_SLICE(Wave_Frames, Wave_Frame const);

typedef struct {
  SDL_Process *process;
} Video;

[[nodiscard]] bool video_start(Video *video, char const *path, Int2 size, int rate);
[[nodiscard]] bool video_write(Video *video, Bytes pixels);
[[nodiscard]] bool video_finish(Video *video);
[[nodiscard]] bool wave_save(char const *path, Wave_Frames frames, int rate);
