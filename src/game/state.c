#include "game/state.h"

#include "base/types.h"

void game_init(GameState *state, u64 seed) {
  *state = (GameState){.seed = seed, .random = {seed}};
}

void game_step(GameState *state, Input input) {
  (void)input;
  state->tick += 1;
}

bool game_is_valid(GameState const *state) {
  (void)state;
  return true;
}
