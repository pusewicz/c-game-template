#pragma once

#include "base/types.h"
#include "engine/audio/audio.h"
#include "engine/platform/platform.h"
#include "host/clock.h"
#include "host/module.h"
#include "host/options.h"
#include "host/replay.h"
#include "host/session.h"
#include "host/user_data.h"

typedef struct {
  Window_Scale scale;
  u64 changed;
  bool written;
} Display_Log;

typedef struct {
  Options options;
  char const *library_name;
  Arena arena;
  Window window;
  Audio audio;
  Module module;
  Clock clock;
  Display_Log display;
  Frame frame;
  Settings settings;
  User_Data user_data;
  Session session;
  Replay replay;
  int save_revision;
  u64 started;
  u64 last_frame;
  int frames;
} App;

[[nodiscard]] App *app_create(void);
void app_free(App *app);

[[nodiscard]] bool app_start(void *user_data, Window *window);
void app_frame(void *user_data, Window *window);
void app_stop(void *user_data);

void app_update(App *app, Window_Input const *input, Prompts const *prompts, f64 seconds);
void app_apply_settings(App *app, Window *window);
[[nodiscard]] bool app_load_assets(App *app);

void display_update(App *app, Window *window);
