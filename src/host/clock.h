#pragma once

#include <SDL3/SDL.h>

#include "base/types.h"
#include "shared/input.h"

constexpr f64 MAX_FRAME_SECONDS = 0.1;

typedef struct {
  f64 left;
  Actions pressed;
  SDL_Time wall;
} Clock;

[[nodiscard]] int clock_advance(Clock *clock, f64 seconds, Actions pressed);
[[nodiscard]] Actions clock_take_pressed(Clock *clock);
[[nodiscard]] f32 clock_tick_fraction(Clock const *clock);
[[nodiscard]] bool clock_slept(Clock *clock, SDL_Time now);
