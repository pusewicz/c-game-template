#pragma once

#include "base/bytes.h"
#include "base/types.h"
#include "shared/frame.h"
#include "shared/input.h"
#include "shared/picture.h"
#include "shared/settings.h"

constexpr int TICKS_PER_SECOND = 60;

constexpr f64 TICK_SECONDS = 1.0 / TICKS_PER_SECOND;

typedef struct {
  Picture_Assets picture;
  Byte_Files sounds;
} Assets;

typedef struct {
  usize size;
  usize align;
  u64 layout;
} Memory_Block;

typedef struct {
  u64 seed;
  u64 tick;
  u64 hash;
  bool valid;
  bool bot_finished;
  int save_revision;
} Status;

typedef struct {
  f32 seconds;
  f32 tick_fraction;
  Actions pressed;
  Device device;
  Prompt prompts[ACTION_COUNT];
  bool captured;
  bool interrupted;
} View_Input;

typedef struct {
  u32 version;
  usize size;
  u64 layout;
} Save_Format;

typedef struct {
  Assets assets;
  Memory_Block game;
  Memory_Block view;
  Save_Format save;
  void (*game_init)(void *game, u64 seed);
  void (*game_step)(void *game, Input input);
  Input (*game_bot)(void const *game);
  Status (*game_status)(void const *game);
  void (*game_save)(void const *game, usize size, void *data);
  bool (*game_load)(void *game, u32 version, Bytes data);
  void (*view_init)(void *view, void const *game);
  void (*view_update)(void *view, void const *game, View_Input const *input, Settings *settings,
                      Frame *frame);
} Api;
