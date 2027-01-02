#include "host/app.h"

#include "base/types.h"
#include "engine/profiler/profiler.h"

static constexpr usize ARENA_SIZE = (usize)64 * 1024 * 1024;
static constexpr u64 FRAME_TIME = (u64)SDL_NS_PER_SECOND / TICKS_PER_SECOND;

App *app_create(void) {
  App *app = SDL_calloc(1, sizeof *app);
  void *memory = SDL_aligned_alloc(ARENA_ALIGN, ARENA_SIZE);
  GUARD(app != nullptr && memory != nullptr);
  app->options = options_default();
  app->arena = arena_make(memory, ARENA_SIZE);
  return app;
}

void app_free(App *app) {
  void *memory = app->arena.memory;
  arena_release(&app->arena);
  SDL_aligned_free(memory);
  SDL_free(app);
}

bool app_load_assets(App *app) {
  return audio_set_sounds(&app->audio, app->module.api.assets.sounds);
}

void app_apply_settings(App *app, Window *window) {
  f32 levels[VOLUME_COUNT];
  for (int volume = 0; volume < VOLUME_COUNT; volume++) {
    f32 const level = (f32)app->settings.volumes[volume] / (f32)VOLUME_STEPS;
    levels[volume] = level * level;
  }
  Audio_Volumes const volumes = {
      .master = app->options.mute ? 0 : levels[VOLUME_MASTER],
      .groups =
          {
              [SOUND_EFFECTS] = levels[VOLUME_EFFECTS],
              [SOUND_MUSIC] = levels[VOLUME_MUSIC],
              [SOUND_INTERFACE] = levels[VOLUME_INTERFACE],
          },
  };
  audio_set_volume(&app->audio, volumes);
  window_set_bindings(window, &app->settings);
}

[[nodiscard]] static bool start_game(App *app) {
  if (app->replay.loaded) {
    app->user_data.save_locked = true;
    return replay_begin(&app->replay, &app->module);
  }
  Loaded_Save const save = user_data_load_game(&app->user_data, &app->arena, &app->module);
  char name[SESSION_NAME_SIZE];
  if (user_data_is_open(&app->user_data) &&
      session_open(&app->session, app->user_data.directory, &app->module, save, name)) {
    add_fact("Replay", name);
  }
  return true;
}

bool app_start(void *user_data, Window *window) {
  App *app = user_data;
  app->started = SDL_GetTicksNS();
  app->last_frame = app->started;
  if (!module_init(&app->module, app->library_name, app->options.seed)) {
    return false;
  }
  add_fact("Video", SDL_GetCurrentVideoDriver());
  if (!audio_init(&app->audio, nullptr)) {
    return false;
  }
  if (!audio_open_output(&app->audio)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The game runs without sound");
  }
  if (!app_load_assets(app)) {
    return false;
  }
  app->settings = user_data_load_settings(&app->user_data, &app->arena);
  if (!start_game(app)) {
    return false;
  }
  app_apply_settings(app, window);
  if (app->settings.full_screen) {
    window_set_full_screen(window, true);
  }
  display_update(app, window);
  crash_test(app->options.crash, app->options.crash_to_system);
  return true;
}

void app_stop(void *user_data) {
  App *app = user_data;
  session_close(&app->session, SESSION_END);
  audio_destroy(&app->audio);
  module_destroy(&app->module);
}

[[nodiscard]] static bool step_game(App *app, Input input) {
  PROFILE_ZONE("Tick");
  Module *m = &app->module;
  input.pressed = clock_take_pressed(&app->clock);
  if (app->replay.loaded) {
    if (!replay_input(&app->replay, &input)) {
      return false;
    }
  } else if (app->options.bot) {
    input = m->api.game_bot(m->game);
  }
  session_input(&app->session, input);
  m->api.game_step(m->game, input);
  session_hash(&app->session, m);
  replay_hash(&app->replay, m);
  return true;
}

void app_update(App *app, Window_Input const *input, Prompts const *prompts, f64 seconds) {
  PROFILE_ZONE("Update");
  Module *m = &app->module;
  if (!app->frame.paused && !input->interrupted) {
    int const ticks = clock_advance(&app->clock, seconds, input->input.pressed);
    for (int tick = 0; tick < ticks; tick++) {
      if (!step_game(app, input->input)) {
        break;
      }
    }
  }
  View_Input view_input = {
      .seconds = (f32)SDL_min(seconds, MAX_FRAME_SECONDS),
      .tick_fraction = clock_tick_fraction(&app->clock),
      .pressed = input->input.pressed,
      .device = input->device,
      .captured = input->has_captured,
      .interrupted = input->interrupted,
  };
  static_assert(sizeof view_input.prompts == sizeof prompts->prompts);
  SDL_memcpy(view_input.prompts, prompts->prompts, sizeof view_input.prompts);
  frame_clear(&app->frame);
  m->api.view_update(m->view, m->game, &view_input, &app->settings, &app->frame);
  bool const paused[SOUND_GROUP_COUNT] = {
      [SOUND_EFFECTS] = app->frame.paused,
      [SOUND_MUSIC] = app->frame.paused,
  };
  audio_set_paused(&app->audio, paused);
  Sound_Requests const sounds = {.count = (usize)app->frame.sound_count, .data = app->frame.sounds};
  Loop_Requests const loops = {.count = (usize)app->frame.loop_count, .data = app->frame.loops};
  audio_update(&app->audio, sounds, loops);
}

static void take_window_changes(App *app, Window *window, Window_Input const *input) {
  Settings const before = app->settings;
  if (input->has_captured) {
    bindings_assign(&app->settings, input->captured);
    window_set_bindings(window, &app->settings);
  }
  if (input->full_screen_changed) {
    app->settings.full_screen = input->full_screen;
  }
  if (!settings_equal(&app->settings, &before)) {
    user_data_store_settings(&app->user_data, &app->settings);
  }
}

static void store_game(App *app) {
  PROFILE_ZONE("Store game");
  int const revision = module_status(&app->module).save_revision;
  if (revision != app->save_revision) {
    app->save_revision = revision;
    user_data_store_game(&app->user_data, &app->arena, &app->module);
  }
}

static void wait_for_next_frame(App const *app) {
  PROFILE_ZONE("Wait");
  u64 const now = SDL_GetTicksNS();
  u64 const next = app->last_frame + FRAME_TIME;
  if (now < next) {
    SDL_DelayNS(next - now);
  }
}

static void check_frame_limit(App *app, Window *window) {
  app->frames += 1;
  if (app->frames == app->options.frames) {
    SDL_Log("Ran %d frames", app->frames);
    window_quit(window, false);
  }
}

[[nodiscard]] static bool reload_module(App *app) {
  Module_Change const change = module_poll(&app->module);
  if (!change.reloaded) {
    return true;
  }
  if (!app_load_assets(app)) {
    return false;
  }
  session_close(&app->session, SESSION_RELOAD);
  if (change.game_reset) {
    app->save_revision = 0;
    user_data_load_game(&app->user_data, &app->arena, &app->module);
  }
  return true;
}

static void update_from_window(App *app, Window *window) {
  u64 const now = SDL_GetTicksNS();
  f64 const seconds = (f64)(now - app->last_frame) / SDL_NS_PER_SECOND;
  app->last_frame = now;
  SDL_Time wall = 0;
  SDL_GetCurrentTime(&wall);

  Window_Input input = window_take_input(window);
  bool const slept = clock_slept(&app->clock, wall);
  input.interrupted |= slept;
  take_window_changes(app, window, &input);
  Settings const previous = app->settings;
  Prompts const prompts = window_prompts(window);
  app_update(app, &input, &prompts, seconds);
  if (!settings_equal(&app->settings, &previous)) {
    app_apply_settings(app, window);
    if (app->settings.full_screen != previous.full_screen) {
      window_set_full_screen(window, app->settings.full_screen);
    }
    user_data_store_settings(&app->user_data, &app->settings);
  }
  window->capturing = app->frame.capturing;
  window->capture = app->frame.capture;
}

void app_frame(void *user_data, Window *window) {
  App *app = user_data;
  arena_reset(&app->arena);
  if (!reload_module(app)) {
    window_quit(window, true);
    return;
  }
  update_from_window(app, window);
  if (app->frame.quit) {
    window_quit(window, false);
  }
  audio_set_output_active(&app->audio, !window_is_away(window));
  store_game(app);
  display_update(app, window);
  check_frame_limit(app, window);
  if (app->replay.end != REPLAY_RUNNING) {
    window_quit(window, !replay_report(&app->replay));
  }
  if (!BROWSER_TIMES_FRAMES) {
    wait_for_next_frame(app);
  }
  profiler_mark_frame();
}
