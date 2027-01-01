#pragma once

#include "base/slice.h"
#include "base/types.h"

typedef struct {
  f32 left;
  f32 right;
} Wave_Frame;

DEFINE_SLICE(Wave_Frames, Wave_Frame const);

[[nodiscard]] bool wave_save(char const *path, Wave_Frames frames, int rate);
