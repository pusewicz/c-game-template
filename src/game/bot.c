#include "game/bot.h"

#include "shared/api.h"

// GAME: replace with a bot that finishes one run of your game.
Input bot_input(GameState const *state) {
  (void)state;
  return (Input){};
}

bool bot_finished(GameState const *state) {
  return state->tick >= TICKS_PER_SECOND;
}
