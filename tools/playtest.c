#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "base/types.h"
#include "engine/cleanup.h"
#include "module/module.h"

static constexpr u64 HASH_PRIME = 0x100000001b3;
static constexpr u64 TICK_LIMIT = 300 * (u64)TICKS_PER_SECOND;

static Status play(API const *api, void *game, u64 seed) {
  api->game_init(game, seed);
  for (;;) {
    Status const status = api->game_status(game);
    if (!status.valid || status.bot_finished || status.tick >= TICK_LIMIT) {
      return status;
    }
    api->game_step(game, api->game_bot(game));
  }
}

WRAPS static u64 join_hash(u64 hash, u64 value) {
  return (hash ^ value) * HASH_PRIME;
}

int main(int argc, char *argv[]) {
  unsigned long const seeds = argc > 1 ? strtoul(argv[1], nullptr, 10) : 100;
  if (seeds == 0) {
    (void)fprintf(stderr, "Give the number of seeds\n");
    return 1;
  }
  API const api = module_api(nullptr, (Profiler){});
  FREE_LATER void *game = SDL_calloc(1, api.game.size);
  GUARD(game != nullptr);
  unsigned long finished = 0;
  u64 hash = 0;
  u64 slowest = 0;
  for (u64 seed = 1; seed <= seeds; seed++) {
    Status const status = play(&api, game, seed);
    hash = join_hash(hash, status.hash);
    if (!status.valid) {
      (void)printf("Seed %" PRIu64 " has a wrong state at tick %" PRIu64 "\n", seed, status.tick);
    } else if (!status.bot_finished) {
      (void)printf("Seed %" PRIu64 ": the bot did not finish\n", seed);
    } else {
      finished += 1;
      slowest = status.tick > slowest ? status.tick : slowest;
    }
  }
  (void)printf(
      "The bot finished %lu of %lu games. The longest game took %.1f s. State hash %" PRIx64 "\n",
      finished, seeds, (f64)slowest * TICK_SECONDS, hash);
  return finished == seeds ? 0 : 1;
}
