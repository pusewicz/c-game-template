#include <SDL3/SDL_main.h>

#include "base/types.h"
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

[[nodiscard]] static bool play(App *app) {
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
  };
  bool const succeeded = window_run(&app->window, &desc, callbacks);
  if (!succeeded && app->options.frames == 0) {
    platform_show_failure(GAME_NAME, START_FAILURE);
  }
  user_data_close(data);
  return succeeded;
}

[[nodiscard]] static bool run(App *app) {
  if (app->options.seed == 0) {
    app->options.seed = 1 + (u64)SDL_rand(99999);
  }
  if (app->options.replay[0] != '\0') {
    if (!replay_load(&app->replay, app->options.replay)) {
      return false;
    }
    app->options.seed = app->replay.header.seed;
  }
  bool const succeeded = app->options.record[0] != '\0' ? record(app) : play(app);
  replay_destroy(&app->replay);
  return succeeded;
}

int main(int argc, char *argv[]) {
  log_to_console();
  guard_set_handler(crash_guard);
  App *app = app_create();
  app->library_name = LIBRARY_NAME;
  bool succeeded = false;
  switch (options_parse(&app->options, argc, argv)) {
  case OPTIONS_START:
    succeeded = run(app);
    break;
  case OPTIONS_HELP:
    options_print_help();
    succeeded = true;
    break;
  case OPTIONS_WRONG:
    break;
  }
  app_free(app);
  return succeeded ? 0 : 1;
}
