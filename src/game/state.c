#include "game/state.h"

#include "base/types.h"
#include "shared/api.h"

static constexpr Int2 SQUARE_LIMIT = {CANVAS_SMALLEST.x - SQUARE_SIZE,
                                      CANVAS_SMALLEST.y - SQUARE_SIZE};

void game_init(Game_State *state, u64 seed) {
  *state = (Game_State){.seed = seed, .random = {seed}};
  state->square.position.x = (f32)random_index(&state->random, SQUARE_LIMIT.x + 1);
  state->square.position.y = (f32)random_index(&state->random, SQUARE_LIMIT.y + 1);
  state->square.previous = state->square.position;
}

static void move_square(Square *square, Vec2 move) {
  f32 const length = vec2_length(move);
  Vec2 const direction = length > 1 ? vec2_divide(move, length) : move;
  Vec2 const step = vec2_scale(vec2_scale(direction, SQUARE_SPEED), (f32)TICK_SECONDS);
  square->previous = square->position;
  square->position = vec2_add(square->position, step);
  square->position.x = float_clamp(square->position.x, 0, (f32)SQUARE_LIMIT.x);
  square->position.y = float_clamp(square->position.y, 0, (f32)SQUARE_LIMIT.y);
}

void game_step(Game_State *state, Input input) {
  state->tick += 1;
  move_square(&state->square, input.move);
  if (actions_have(input.pressed, ACTION_PRIMARY)) {
    state->beeps += 1;
    state->save.count += 1;
    state->save_revision += 1;
  }
}

bool game_is_valid(Game_State const *state) {
  Vec2 const position = state->square.position;
  return position.x >= 0 && position.x <= (f32)SQUARE_LIMIT.x && position.y >= 0 &&
         position.y <= (f32)SQUARE_LIMIT.y;
}
