#include "host/clock.h"

#include "shared/api.h"

#include "base/types.h"

static constexpr SDL_Time SLEEP_GAP = 3 * SDL_NS_PER_SECOND;

int clock_advance(Clock *clock, f64 seconds, Actions pressed) {
  clock->pressed |= pressed;
  clock->left += SDL_min(seconds, MAX_FRAME_SECONDS);
  int const ticks = (int)(clock->left * TICKS_PER_SECOND + 1e-6);
  clock->left = SDL_max(clock->left - ticks * TICK_SECONDS, 0);
  return ticks;
}

Actions clock_take_pressed(Clock *clock) {
  Actions const pressed = clock->pressed;
  clock->pressed = 0;
  return pressed;
}

f32 clock_tick_fraction(Clock const *clock) {
  return (f32)(clock->left * TICKS_PER_SECOND);
}

bool clock_slept(Clock *clock, SDL_Time now) {
  SDL_Time const previous = clock->wall;
  clock->wall = now;
  return previous != 0 && now - previous > SLEEP_GAP;
}
