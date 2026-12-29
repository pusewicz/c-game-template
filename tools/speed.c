#include <SDL3/SDL.h>
#include <stdio.h>

#include "base/types.h"
#include "engine/cleanup.h"
#include "module/module.h"

enum {
  SAMPLES = 5000,
  TICKS_PER_SAMPLE = 10
};

static u64 rules_times[SAMPLES];
static u64 frame_times[SAMPLES];

static int SDLCALL compare_times(void const *a, void const *b) {
  u64 const *first = a;
  u64 const *second = b;
  return (*first > *second) - (*first < *second);
}

static void report(char const *name, u64 times[SAMPLES]) {
  int const middle_sample = SAMPLES / 2;
  int const slow_sample = SAMPLES - SAMPLES / 100;
  SDL_qsort(times, SAMPLES, sizeof times[0], compare_times);
  f64 const middle = (f64)times[middle_sample] / 1000;
  f64 const slow = (f64)times[slow_sample] / 1000;
  (void)printf("%s %.3f %.3f\n", name, middle, slow);
}

int main(void) {
  Api const api = module_api(nullptr);
  FREE_LATER void *game = SDL_calloc(1, api.game.size);
  FREE_LATER void *view = SDL_calloc(1, api.view.size);
  FREE_LATER Frame *frame = SDL_calloc(1, sizeof *frame);
  GUARD(game != nullptr && view != nullptr && frame != nullptr);
  Settings settings = settings_default();
  View_Input const input = {.seconds = (f32)TICK_SECONDS};
  u64 seed = 1;
  api.game_init(game, seed);
  api.view_init(view, game);
  for (int sample = 0; sample < SAMPLES; sample++) {
    if (api.game_status(game).bot_finished) {
      seed += 1;
      api.game_init(game, seed);
    }
    u64 const start = SDL_GetTicksNS();
    for (int tick = 0; tick < TICKS_PER_SAMPLE; tick++) {
      api.game_step(game, api.game_bot(game));
    }
    u64 const middle = SDL_GetTicksNS();
    frame_clear(frame, picture_layout(CANVAS_SMALLEST, PICTURE_KIND));
    api.view_update(view, game, &input, &settings, frame);
    rules_times[sample] = (middle - start) / TICKS_PER_SAMPLE;
    frame_times[sample] = SDL_GetTicksNS() - middle;
  }
  report("rules", rules_times);
  report("frame", frame_times);
  return 0;
}
