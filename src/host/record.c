#include "host/record.h"

#include "base/types.h"
#include "engine/recorder/recorder.h"

enum {
  RECORD_RATE = 60,
  BLOCK_FRAMES = SAMPLE_RATE / RECORD_RATE
};

static_assert(sizeof(Wave_Frame) == sizeof(Stereo));

typedef struct {
  usize count;
  usize capacity;
  Wave_Frame *frames COUNTED_BY(capacity);
} Samples;

static void add_samples(Samples *samples, Stereo const block[BLOCK_FRAMES]) {
  if (samples->count + BLOCK_FRAMES > samples->capacity) {
    usize const capacity = samples->capacity * 2 + (usize)BLOCK_FRAMES * RECORD_RATE;
    Wave_Frame *frames = SDL_realloc(samples->frames, capacity * sizeof *frames);
    GUARD(frames != nullptr);
    *samples = (Samples){.count = samples->count, .capacity = capacity, .frames = frames};
  }
  SDL_memcpy(&samples->frames[samples->count], block, BLOCK_FRAMES * sizeof *block);
  samples->count += BLOCK_FRAMES;
}

[[nodiscard]] static bool record_step(App *app, Samples *samples) {
  if (module_poll(&app->module).reloaded && !app_load_assets(app)) {
    return false;
  }
  Window_Input const input = {};
  Prompts const prompts = window_prompts(&app->window);
  app_update(app, &input, &prompts, 1.0 / (int)RECORD_RATE);
  Stereo block[BLOCK_FRAMES];
  audio_render(&app->audio, BLOCK_FRAMES, block);
  add_samples(samples, block);
  return true;
}

[[nodiscard]] static bool save_sound(App const *app, Samples const *samples) {
  char path[PATH_SIZE];
  path_join(path, app->options.record, "sound.wav");
  return wave_save(path, (Wave_Frames){.count = samples->count, .data = samples->frames},
                   SAMPLE_RATE);
}

[[nodiscard]] static bool record_start(App *app) {
  Options const *options = &app->options;
  if (!SDL_CreateDirectory(options->record)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the folder: %s", SDL_GetError());
    return false;
  }
  if (!module_init(&app->module, app->library_name, options->seed) ||
      !audio_init(&app->audio, nullptr)) {
    return false;
  }
  if (options->data[0] != '\0' && !user_data_open(&app->user_data, options->data)) {
    return false;
  }
  app->settings = user_data_load_settings(&app->user_data, &app->arena);
  user_data_close(&app->user_data);
  app_apply_settings(app, &app->window);
  return app_load_assets(app) && (!app->replay.loaded || replay_begin(&app->replay, &app->module));
}

[[nodiscard]] static bool record_sound(App *app) {
  int const last = (int)(app->options.seconds * (int)RECORD_RATE + 0.5);
  bool const whole = app->replay.loaded && last == 0;
  Samples samples = {};
  bool stepped = true;
  for (int step = 0; stepped && (whole || step <= last) && app->replay.end == REPLAY_RUNNING;
       step++) {
    stepped = record_step(app, &samples);
  }
  bool const saved = stepped && save_sound(app, &samples);
  SDL_free(samples.frames);
  return saved;
}

bool record(App *app) {
  bool saved = record_start(app) && record_sound(app);
  if (app->module.game != nullptr) {
    Status const status = module_status(&app->module);
    SDL_Log("Seed %" SDL_PRIu64 ", tick %" SDL_PRIu64 ", bot finished: %s, hash %" SDL_PRIx64,
            status.seed, status.tick, status.bot_finished ? "true" : "false", status.hash);
  }
  if (app->replay.loaded && !replay_report(&app->replay)) {
    saved = false;
  }
  audio_destroy(&app->audio);
  module_destroy(&app->module);
  return saved;
}
