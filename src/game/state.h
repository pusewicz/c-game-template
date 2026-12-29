#pragma once

#include "base/types.h"
#include "game/random.h"
#include "game/save.h"
#include "shared/input.h"
#include "shared/picture.h"

constexpr Int2 ROOM_SIZE = CANVAS_SMALLEST;
enum {
  SQUARE_SIZE = 16,
  SQUARE_SPEED = 80
};

// GAME: replace the square, its state and its rules with your own.
// Keep the names game_init, game_step and game_is_valid.
typedef struct {
  Vec2 position;
  Vec2 previous;
} Square;

typedef struct {
  u64 seed;
  Random random;
  u64 tick;
  Square square;
  int beeps;
  Save save;
  int save_revision;
} Game_State;

void game_init(Game_State *state, u64 seed);
void game_step(Game_State *state, Input input);
[[nodiscard]] bool game_is_valid(Game_State const *state);
[[nodiscard]] u64 game_hash(Game_State const *state);
