#pragma once

#include "base/types.h"
#include "engine/hot_reload/hot_reload.h"
#include "shared/api.h"

typedef struct {
  Api api;
  void *game;
  void *view;
  u64 seed;
  bool reloads;
  Loader loader;
} Module;

typedef struct {
  bool reloaded;
  bool game_reset;
} Module_Change;

[[nodiscard]] bool module_init(Module *m, char const *library_name, u64 seed);
void module_start(Module *m, Api const *api, u64 seed);
void module_destroy(Module *m);
[[nodiscard]] Module_Change module_poll(Module *m);
[[nodiscard]] bool module_replace(Module *m, Api const *api);
[[nodiscard]] Status module_status(Module const *m);
