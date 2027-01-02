#include "base/types.h"
#include "game/bot.h"
#include "game/state.h"
#include "shared/api.h"

static constexpr u64 LIMIT_TICKS = 60 * (u64)TICKS_PER_SECOND;

static void play(Game_State *state) {
  while (!bot_finished(state) && state->tick < LIMIT_TICKS) {
    game_step(state, bot_input(state));
    GUARD(game_is_valid(state));
  }
}

static void test_the_same_seed_gives_the_same_game(void) {
  Game_State first;
  Game_State second;
  Game_State other;
  game_init(&first, 7);
  game_init(&second, 7);
  game_init(&other, 8);
  GUARD(game_hash(&first) != game_hash(&other));
  play(&first);
  play(&second);
  GUARD(bot_finished(&first));
  GUARD(game_hash(&first) == game_hash(&second));
}

int main(void) {
  test_the_same_seed_gives_the_same_game();
  return 0;
}
