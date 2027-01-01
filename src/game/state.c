#include "game/state.h"

#include "base/types.h"

void game_init(Game_State *state, u64 seed) {
  *state = (Game_State){.seed = seed, .random = {seed}};
}

void game_step(Game_State *state, Input input) {
  (void)input;
  state->tick += 1;
}

bool game_is_valid(Game_State const *state) {
  (void)state;
  return true;
}
