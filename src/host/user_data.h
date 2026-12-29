#pragma once

#include "base/types.h"
#include "engine/diagnostics/log.h"
#include "engine/storage/storage.h"
#include "host/module.h"

typedef struct {
  char directory[PATH_SIZE];
  Log_File log_file;
  bool save_locked;
} User_Data;

typedef struct {
  u32 version;
  Bytes bytes;
} Loaded_Save;

[[nodiscard]] bool user_data_open(User_Data *data, char const *chosen);
void user_data_close(User_Data *data);
[[nodiscard]] bool user_data_is_open(User_Data const *data);
void user_data_describe_program(void);
void add_fact(char const *name, char const *value);
[[nodiscard]] Settings user_data_load_settings(User_Data const *data, Arena *arena);
void user_data_store_settings(User_Data const *data, Settings const *settings);
Loaded_Save user_data_load_game(User_Data *data, Arena *arena, Module *m);
void user_data_store_game(User_Data const *data, Arena *arena, Module const *m);
