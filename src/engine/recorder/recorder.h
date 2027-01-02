#pragma once

#include "base/slice.h"
#include "base/types.h"

typedef struct {
  f32 left;
  f32 right;
} WaveFrame;

DEFINE_SLICE(WaveFrames, WaveFrame const);

[[nodiscard]] bool wave_save(char const *path, WaveFrames frames, int rate);
