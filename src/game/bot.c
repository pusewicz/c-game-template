#include "game/bot.h"

#include "base/types.h"

// GAME: replace with a bot that finishes one run of your game.
static constexpr f32 ARRIVED_DISTANCE = 1;

static Vec2 const POINTS[] = {{40, 40}, {260, 40}, {260, 120}, {40, 120}};

enum {
  POINT_COUNT = sizeof POINTS / sizeof POINTS[0]
};

Input bot_input(Game_State const *state) {
  if (bot_finished(state)) {
    return (Input){};
  }
  Vec2 const offset = vec2_subtract(POINTS[state->beeps], state->square.position);
  if (vec2_length(offset) < ARRIVED_DISTANCE) {
    return (Input){.pressed = action_bit(ACTION_PRIMARY)};
  }
  return (Input){.move = vec2_normalize(offset)};
}

bool bot_finished(Game_State const *state) {
  return state->beeps >= POINT_COUNT;
}
