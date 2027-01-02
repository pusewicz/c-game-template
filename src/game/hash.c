#include "base/hash.h"

#include "base/types.h"
#include "game/state.h"

// GAME: add each value of your state that the rules change.
u64 game_hash(GameState const *state) {
  u64 hash = HASH_SEED;
  hash = hash_number(hash, state->random.state);
  hash = hash_number(hash, state->tick);
  hash = hash_number(hash, state->save.placeholder);
  return hash;
}
