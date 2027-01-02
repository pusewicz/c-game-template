#pragma once

#include "base/types.h"
#include "engine/diagnostics/log.h"
#include "engine/storage/storage.h"
#include "host/module.h"

typedef struct {
  char directory[PATH_SIZE];
  LogFile log_file;
  bool save_locked;
} UserData;

typedef struct {
  u32 version;
  Bytes bytes;
} LoadedSave;

[[nodiscard]] bool user_data_open(UserData *data, char const *chosen);
void user_data_close(UserData *data);
[[nodiscard]] bool user_data_is_open(UserData const *data);
void user_data_describe_program(void);
void add_fact(char const *name, char const *value);
[[nodiscard]] Settings user_data_load_settings(UserData const *data, Arena *arena);
void user_data_store_settings(UserData const *data, Settings const *settings);
LoadedSave user_data_load_game(UserData *data, Arena *arena, Module *m);
void user_data_store_game(UserData const *data, Arena *arena, Module const *m);
