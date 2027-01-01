#pragma once

#include <SDL3/SDL.h>

#include "base/hash.h"
#include "base/types.h"
#include "base/vector.h"
#include "shared/api.h"

enum {
  STAND_IN_SPEED = 80,
  STAND_IN_BOT_PRESSES = 4,
  STAND_IN_BOT_TICKS = 30
};

typedef struct {
  u32 presses;
} Stand_In_Save;

typedef struct {
  u64 seed;
  u64 tick;
  Vec2 position;
  Stand_In_Save save;
  int save_revision;
} Stand_In_Game;

typedef struct {
  bool paused;
} Stand_In_View;

static inline void stand_in_init(void *game, u64 seed) {
  *(Stand_In_Game *)game = (Stand_In_Game){.seed = seed, .position = {(f32)(seed % 100), 0}};
}

static inline void stand_in_step(void *game, Input input) {
  Stand_In_Game *state = game;
  Vec2 const move = vec2_scale(vec2_normalize(input.move), STAND_IN_SPEED);
  state->tick += 1;
  state->position = vec2_add(state->position, vec2_scale(move, (f32)TICK_SECONDS));
  if (actions_have(input.pressed, ACTION_PRIMARY)) {
    state->save.presses += 1;
    state->save_revision += 1;
  }
}

static inline Input stand_in_bot(void const *game) {
  Stand_In_Game const *state = game;
  Input input = {.move = {1, 0.5f}};
  if (state->tick % STAND_IN_BOT_TICKS == 0) {
    input.pressed = action_bit(ACTION_PRIMARY);
  }
  return input;
}

static inline Status stand_in_status(void const *game) {
  Stand_In_Game const *state = game;
  u64 hash = hash_number(HASH_SEED, state->tick);
  hash = hash_float(hash, state->position.x);
  hash = hash_float(hash, state->position.y);
  hash = hash_number(hash, state->save.presses);
  return (Status){
      .seed = state->seed,
      .tick = state->tick,
      .hash = hash,
      .valid = true,
      .bot_finished = state->save.presses >= STAND_IN_BOT_PRESSES,
      .save_revision = state->save_revision,
  };
}

static inline void stand_in_save(void const *game, usize size, void *data) {
  Stand_In_Game const *state = game;
  GUARD(size == sizeof state->save);
  SDL_memcpy(data, &state->save, sizeof state->save);
}

[[nodiscard]] static inline bool stand_in_load(void *game, u32 version, Bytes data) {
  Stand_In_Game *state = game;
  if (version != 1 || data.count != sizeof state->save) {
    return false;
  }
  SDL_memcpy(&state->save, data.data, sizeof state->save);
  return true;
}

static inline void stand_in_view_init(void *view, void const *game) {
  (void)game;
  *(Stand_In_View *)view = (Stand_In_View){};
}

static inline void stand_in_view_update(void *view, void const *game, View_Input const *input,
                                        Settings *settings, Frame *frame) {
  (void)game;
  (void)settings;
  Stand_In_View *state = view;
  if (input->interrupted) {
    state->paused = true;
  } else if (actions_have(input->pressed, ACTION_MENU)) {
    state->paused = !state->paused;
  }
  frame->paused = state->paused;
}

static inline Api stand_in_api(void) {
  return (Api){
      .game = {sizeof(Stand_In_Game), alignof(Stand_In_Game), 1},
      .view = {sizeof(Stand_In_View), alignof(Stand_In_View), 1},
      .save = {1, sizeof(Stand_In_Save), 1},
      .game_init = stand_in_init,
      .game_step = stand_in_step,
      .game_bot = stand_in_bot,
      .game_status = stand_in_status,
      .game_save = stand_in_save,
      .game_load = stand_in_load,
      .view_init = stand_in_view_init,
      .view_update = stand_in_view_update,
  };
}
