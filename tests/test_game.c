#include "base/types.h"
#include "game/bot.h"
#include "game/state.h"
#include "shared/api.h"

static constexpr u64 LIMIT_TICKS = 60 * (u64)TICKS_PER_SECOND;

static void play(Game_State *state) {
  while (!bot_finished(state) && state->tick < LIMIT_TICKS) {
    game_step(state, bot_input(state));
  }
}

static void test_the_same_seed_gives_the_same_game(void) {
  Game_State first;
  Game_State second;
  Game_State other;
  game_init(&first, 7);
  game_init(&second, 7);
  game_init(&other, 8);
  GUARD(!vec2_equal(first.square.position, other.square.position));
  play(&first);
  play(&second);
  GUARD(bot_finished(&first));
  GUARD(game_hash(&first) == game_hash(&second));
  GUARD(first.tick == second.tick && first.random.state == second.random.state);
}

static void test_the_square_stays_inside_the_screen(void) {
  Vec2 const moves[] = {{-1, -0.3f}, {1, 0.3f}, {0.2f, -1}, {-0.2f, 1}};
  for (int index = 0; index < 4; index++) {
    Game_State state;
    game_init(&state, 3);
    for (int tick = 0; tick < 10 * TICKS_PER_SECOND; tick++) {
      game_step(&state, (Input){.move = moves[index]});
      GUARD(game_is_valid(&state));
    }
  }
}

static void test_one_press_counts_one_time_and_changes_the_save(void) {
  Game_State state;
  game_init(&state, 1);
  game_step(&state, (Input){.pressed = action_bit(ACTION_PRIMARY)});
  game_step(&state, (Input){.held = action_bit(ACTION_PRIMARY)});
  GUARD(state.beeps == 1);
  GUARD(state.save.count == 1);
  GUARD(state.save_revision == 1);
}

int main(void) {
  test_the_same_seed_gives_the_same_game();
  test_the_square_stays_inside_the_screen();
  test_one_press_counts_one_time_and_changes_the_save();
  return 0;
}
