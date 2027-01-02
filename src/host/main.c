#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

#include "base/types.h"
#include "engine/profiler/profiler.h"
#include "game_info.h"
#include "host/app.h"
#include "host/record.h"

#ifdef HOT_RELOAD
static char const *const LIBRARY_NAME = "module";
#else
static char const *const LIBRARY_NAME = nullptr;
#endif

static constexpr Int2 WINDOW_SIZE = {1280, 720};
static constexpr Int2 WINDOW_MINIMUM = {320, 180};
static char const START_FAILURE[] =
    "The game cannot start. Install the newest system and graphics updates, and try again.";

[[nodiscard]] static SDL_AppResult result(bool succeeded) {
  return succeeded ? SDL_APP_SUCCESS : SDL_APP_FAILURE;
}

[[nodiscard]] static bool SDLCALL run_last_frame(void *user_data, SDL_Event *event) {
  App *app = user_data;
  Window *window = &app->window;
  if (event->type == SDL_EVENT_WINDOW_HIDDEN && !window->quit_requested) {
    window_handle_event(window, event);
    app_frame(app, window);
  }
  return true;
}

[[nodiscard]] static bool watch_last_frame(App *app) {
  if (BROWSER_TIMES_FRAMES && !SDL_AddEventWatch(run_last_frame, app)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot watch the events: %s", SDL_GetError());
    return false;
  }
  return true;
}

[[nodiscard]] static SDL_AppResult play(App *app) {
  app->playing = true;
  UserData *data = &app->user_data;
  if (!user_data_open(data, app->options.data)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The game does not keep settings, saves and logs");
  } else if (log_open(&data->log_file, data->directory)) {
    crash_rotate(data->directory);
    crash_install(data->directory);
  }
  user_data_describe_program();
  platform_log_dpi_awareness();

  WindowDesc const desc = {
      .title = GAME_WINDOW_TITLE,
      .id = GAME_BUNDLE_ID,
      .version = GAME_VERSION,
      .size = WINDOW_SIZE,
      .minimum = WINDOW_MINIMUM,
  };
  Window *window = &app->window;
  bool const started = window_open(window, &desc) && app_start(app, window) &&
                       watch_last_frame(app) && window_show(window);
  return started ? SDL_APP_CONTINUE : SDL_APP_FAILURE;
}

[[nodiscard]] static SDL_AppResult run(App *app) {
  if (app->options.seed == 0) {
    app->options.seed = 1 + (u64)SDL_rand(99999);
  }
  if (app->options.replay[0] != '\0') {
    if (!replay_load(&app->replay, app->options.replay)) {
      return SDL_APP_FAILURE;
    }
    app->options.seed = app->replay.header.seed;
  }
  return app->options.record[0] != '\0' ? result(record(app)) : play(app);
}

static void stop_play(App *app, bool failed) {
  SDL_RemoveEventWatch(run_last_frame, app);
  app_stop(app);
  window_close(&app->window);
  if (failed && app->options.frames == 0) {
    platform_show_failure(GAME_NAME, START_FAILURE);
  }
}

SDL_AppResult SDL_AppInit(void **state, int argc, char *argv[]) {
  log_to_console();
  guard_set_handler(crash_guard);
  profiler_set(profiler_tracy());
  App *app = app_create();
  *state = app;
  app->library_name = LIBRARY_NAME;
  switch (options_parse(&app->options, argc, argv)) {
  case OPTIONS_START:
    return run(app);
  case OPTIONS_HELP:
    options_print_help();
    return SDL_APP_SUCCESS;
  case OPTIONS_WRONG:
    return SDL_APP_FAILURE;
  }
  unreachable();
}

SDL_AppResult SDL_AppEvent(void *state, SDL_Event *event) {
  GUARD(SDL_IsMainThread());
  App *app = state;
  window_handle_event(&app->window, event);
  return window_result(&app->window);
}

SDL_AppResult SDL_AppIterate(void *state) {
  App *app = state;
  Window *window = &app->window;
  window_start_frame(window);
  if (!window->quit_requested) {
    app_frame(app, window);
  }
  return window_result(window);
}

void SDL_AppQuit(void *state, SDL_AppResult last) {
  App *app = state;
  if (app->playing) {
    stop_play(app, last == SDL_APP_FAILURE);
  }
  user_data_close(&app->user_data);
  replay_destroy(&app->replay);
  app_free(app);
}
