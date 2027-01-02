#include "game/bot.h"

#include "shared/api.h"

// GAME: replace with a bot that finishes one run of your game.
Input bot_input(Game_State const *state) {
  (void)state;
  return (Input){};
}

bool bot_finished(Game_State const *state) {
  return state->tick >= TICKS_PER_SECOND;
}
