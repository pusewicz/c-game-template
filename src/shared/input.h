#pragma once

#include "base/types.h"
#include "base/vector.h"

enum {
  PROMPT_LIMIT = 20
};

// TODO-UPDATE-COMMENT: There is no menu now. ACTION_MENU pauses the game
// ---
// GAME: add your actions. The menu needs those that are here.
typedef enum Action : u8 {
  ACTION_UP,
  ACTION_DOWN,
  ACTION_LEFT,
  ACTION_RIGHT,
  ACTION_PRIMARY,
  ACTION_MENU,
  ACTION_COUNT,
} Action;

typedef u32 Actions;

static_assert(ACTION_COUNT <= 32);

typedef struct {
  Vec2 move;
  Actions held;
  Actions pressed;
} Input;

typedef enum Device : u8 {
  DEVICE_KEYBOARD,
  DEVICE_GAMEPAD,
  DEVICE_COUNT,
} Device;

typedef struct {
  char name[PROMPT_LIMIT + 1];
  char position_name[PROMPT_LIMIT + 1];
} Prompt;

static inline Actions action_bit(Action action) {
  return (Actions)1 << action;
}

[[nodiscard]] static inline bool actions_have(Actions actions, Action action) {
  return (actions & action_bit(action)) != 0;
}

[[nodiscard]] static inline bool input_equal(Input a, Input b) {
  return vec2_equal(a.move, b.move) && a.held == b.held && a.pressed == b.pressed;
}
