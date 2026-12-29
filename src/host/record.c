#include "host/record.h"

#include "base/defer.h"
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

[[nodiscard]] static bool record_step(App *app, Picture_Layout layout, Samples *samples) {
  if (module_poll(&app->module).reloaded && !app_load_assets(app)) {
    return false;
  }
  Window_Input const input = {.interrupted = app_opens_menu(app)};
  Prompts const prompts = window_prompts(&app->window);
  app_update(app, &input, &prompts, 1.0 / (int)RECORD_RATE, layout);
  Stereo block[BLOCK_FRAMES];
  audio_render(&app->audio, BLOCK_FRAMES, block);
  if (samples != nullptr) {
    add_samples(samples, block);
  }
  return true;
}

[[nodiscard]] static bool capture(App *app, Int2 size, Image *image) {
  Target target;
  if (!capture_begin(&app->renderer, size, &target)) {
    return false;
  }
  bool const drawn = passes_draw(&app->passes, &app->renderer, &target, &app->frame.picture);
  if (!capture_end(&app->renderer, &target, image)) {
    return false;
  }
  if (!drawn) {
    image_free(image);
  }
  return drawn;
}

[[nodiscard]] static bool record_picture(App *app, Int2 size) {
  DEFER(image_free) Image image = {};
  if (!capture(app, size, &image)) {
    return false;
  }
  char path[PATH_SIZE];
  path_join(path, app->options.record, "picture.png");
  return image_save(&image, path);
}

[[nodiscard]] static bool record_frame(App *app, Video *video, Int2 size) {
  DEFER(image_free) Image image = {};
  if (!capture(app, size, &image)) {
    return false;
  }
  Bytes const bytes = {
      .count = image.count * sizeof(Pixel),
      .data = (u8 const *)image.pixels,
  };
  return video_write(video, bytes);
}

[[nodiscard]] static bool record_sound(App const *app, Samples const *samples) {
  char path[PATH_SIZE];
  path_join(path, app->options.record, "sound.wav");
  return wave_save(path, (Wave_Frames){.count = samples->count, .data = samples->frames},
                   SAMPLE_RATE);
}

[[nodiscard]] static bool record_video(App *app, Int2 size, int count) {
  Picture_Layout const layout = picture_layout(size, PICTURE_KIND);
  char path[PATH_SIZE];
  path_join(path, app->options.record, "picture.mp4");
  Samples samples = {};
  Video video = {};
  bool const started = video_start(&video, path, size, RECORD_RATE);
  bool stepped = true;
  bool drawn = started;
  for (int step = 0; stepped && step < count && app->replay.end == REPLAY_RUNNING; step++) {
    stepped = record_step(app, layout, &samples);
    drawn = stepped && drawn && record_frame(app, &video, size);
  }
  bool const finished = started && video_finish(&video);
  bool const heard = stepped && record_sound(app, &samples);
  SDL_free(samples.frames);
  if (heard && !(drawn && finished)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "There is no complete video. The sound file is complete");
  }
  return heard && drawn && finished;
}

[[nodiscard]] static bool record_shot(App *app, Int2 size, int last, bool whole) {
  Picture_Layout const layout = picture_layout(size, PICTURE_KIND);
  Samples samples = {};
  bool stepped = true;
  for (int step = 0; stepped && (whole || step <= last) && app->replay.end == REPLAY_RUNNING;
       step++) {
    stepped = record_step(app, layout, &samples);
  }
  bool const saved = stepped && record_picture(app, size) && record_sound(app, &samples);
  SDL_free(samples.frames);
  return saved;
}

[[nodiscard]] static bool skip_steps(App *app, Int2 size, int count) {
  Picture_Layout const layout = picture_layout(size, PICTURE_KIND);
  for (int step = 0; step < count; step++) {
    if (!record_step(app, layout, nullptr)) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] static bool record_start(App *app) {
  Options const *options = &app->options;
  if (!SDL_CreateDirectory(options->record)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the folder: %s", SDL_GetError());
    return false;
  }
  if (!module_init(&app->module, app->library_name, options->seed) ||
      !renderer_init(&app->renderer, nullptr) || !passes_init(&app->passes, &app->renderer) ||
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

[[nodiscard]] static bool record_all(App *app) {
  Options const *options = &app->options;
  Int2 const size = {options->width, options->height};
  int const first = (int)(options->from * (int)RECORD_RATE + 0.5);
  int const count = (int)(options->seconds * (int)RECORD_RATE + 0.5);
  if (count > 0) {
    return skip_steps(app, size, first) && record_video(app, size, count);
  }
  return record_shot(app, size, first, app->replay.loaded && first == 0);
}

bool record(App *app) {
  bool saved = record_start(app) && record_all(app);
  if (app->module.game != nullptr) {
    Status const status = module_status(&app->module);
    SDL_Log("Seed %" SDL_PRIu64 ", tick %" SDL_PRIu64 ", bot finished: %s, hash %" SDL_PRIx64,
            status.seed, status.tick, status.bot_finished ? "true" : "false", status.hash);
  }
  if (app->replay.loaded && !replay_report(&app->replay)) {
    saved = false;
  }
  app_destroy_renderer(app);
  audio_destroy(&app->audio);
  module_destroy(&app->module);
  return saved;
}
