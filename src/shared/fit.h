#pragma once

#include "base/types.h"
#include "shared/picture.h"

typedef struct {
  Int2 source;
  Int2 source_size;
  Int2 output;
  Int2 output_size;
} Fit;

typedef struct {
  Vec2 position;
  bool inside;
} Canvas_Point;

[[nodiscard]] int fit_steps(Int2 picture, Int2 output);
[[nodiscard]] Fit fit_whole_steps(Int2 picture, Int2 output);
[[nodiscard]] int canvas_scale(Picture_Layout layout, Int2 output);
[[nodiscard]] Canvas_Point window_to_canvas(Vec2 point, f32 density, Int2 output,
                                            Picture_Layout layout);
