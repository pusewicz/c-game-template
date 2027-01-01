#pragma once

#include "base/types.h"
#include "game/random.h"
#include "game/save.h"
#include "shared/input.h"

// TODO-UPDATE-COMMENT: There is no square now. The state is empty, and a new game adds its own
// fields and rules
// ---
// GAME: replace the square, its state and its rules with your own.
// Keep the names game_init, game_step and game_is_valid.
typedef struct {
  u64 seed;
  Random random;
  u64 tick;
  Save save;
  int save_revision;
} Game_State;

void game_init(Game_State *state, u64 seed);
void game_step(Game_State *state, Input input);
[[nodiscard]] bool game_is_valid(Game_State const *state);
[[nodiscard]] u64 game_hash(Game_State const *state);
