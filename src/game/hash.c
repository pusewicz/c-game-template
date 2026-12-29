#include "base/hash.h"

#include "base/types.h"
#include "game/state.h"

// GAME: add each value of your state that the rules change.
u64 game_hash(Game_State const *state) {
  u64 hash = HASH_SEED;
  hash = hash_number(hash, state->random.state);
  hash = hash_number(hash, state->tick);
  hash = hash_float(hash, state->square.position.x);
  hash = hash_float(hash, state->square.position.y);
  hash = hash_number(hash, (u64)state->beeps);
  hash = hash_number(hash, state->save.count);
  return hash;
}
