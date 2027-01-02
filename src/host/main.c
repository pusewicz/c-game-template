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

[[nodiscard]] static int finish(void *user_data, bool succeeded) {
  App *app = user_data;
  user_data_close(&app->user_data);
  replay_destroy(&app->replay);
  app_free(app);
  return succeeded ? 0 : 1;
}

[[nodiscard]] static int finish_play(void *user_data, bool succeeded) {
  App const *app = user_data;
  if (!succeeded && app->options.frames == 0) {
    platform_show_failure(GAME_NAME, START_FAILURE);
  }
  return finish(user_data, succeeded);
}

[[nodiscard]] static int play(App *app) {
  User_Data *data = &app->user_data;
  if (!user_data_open(data, app->options.data)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The game does not keep settings, saves and logs");
  } else if (log_open(&data->log_file, data->directory)) {
    crash_rotate(data->directory);
    crash_install(data->directory);
  }
  user_data_describe_program();
  platform_log_dpi_awareness();

  Window_Desc const desc = {
      .title = GAME_WINDOW_TITLE,
      .id = GAME_BUNDLE_ID,
      .version = GAME_VERSION,
      .size = WINDOW_SIZE,
      .minimum = WINDOW_MINIMUM,
  };
  Callbacks const callbacks = {
      .user_data = app,
      .start = app_start,
      .frame = app_frame,
      .stop = app_stop,
      .finish = finish_play,
  };
  return window_run(&app->window, &desc, callbacks);
}

[[nodiscard]] static int run(App *app) {
  if (app->options.seed == 0) {
    app->options.seed = 1 + (u64)SDL_rand(99999);
  }
  if (app->options.replay[0] != '\0') {
    if (!replay_load(&app->replay, app->options.replay)) {
      return finish(app, false);
    }
    app->options.seed = app->replay.header.seed;
  }
  return app->options.record[0] != '\0' ? finish(app, record(app)) : play(app);
}

int main(int argc, char *argv[]) {
  log_to_console();
  guard_set_handler(crash_guard);
  profiler_set(profiler_tracy());
  App *app = app_create();
  app->library_name = LIBRARY_NAME;
  switch (options_parse(&app->options, argc, argv)) {
  case OPTIONS_START:
    return run(app);
  case OPTIONS_HELP:
    options_print_help();
    return finish(app, true);
  case OPTIONS_WRONG:
    return finish(app, false);
  }
  unreachable();
}
