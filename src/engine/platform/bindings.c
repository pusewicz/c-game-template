#include "base/enum_list.h"
#include "base/types.h"
#include "engine/platform/platform_internal.h"

// TODO-UPDATE-COMMENT: Each line now has the action, its key and its button
// ---
// GAME: choose the default keys, and below them the default buttons.
#define BINDING_LIST(X)                                                                            \
  X(ACTION_UP, SDL_SCANCODE_W, SDL_GAMEPAD_BUTTON_DPAD_UP)                                         \
  X(ACTION_DOWN, SDL_SCANCODE_S, SDL_GAMEPAD_BUTTON_DPAD_DOWN)                                     \
  X(ACTION_LEFT, SDL_SCANCODE_A, SDL_GAMEPAD_BUTTON_DPAD_LEFT)                                     \
  X(ACTION_RIGHT, SDL_SCANCODE_D, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)                                   \
  X(ACTION_PRIMARY, SDL_SCANCODE_SPACE, SDL_GAMEPAD_BUTTON_SOUTH)                                  \
  X(ACTION_MENU, SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_START)

#define DEFAULT_KEY(action, key, button) [action] = (key),
#define DEFAULT_BUTTON(action, key, button) [action] = (button) + BUTTON_OFFSET,

ENUM_LIST_IS_COMPLETE(BINDING_LIST, ACTION_COUNT);

static Codes const DEFAULT_KEYS = {{BINDING_LIST(DEFAULT_KEY)}};
static Codes const DEFAULT_BUTTONS = {{BINDING_LIST(DEFAULT_BUTTON)}};

typedef struct {
  SDL_Scancode code;
  Action action;
} Extra_Key;

static Extra_Key const EXTRA_KEYS[] = {
    {SDL_SCANCODE_UP, ACTION_UP},          {SDL_SCANCODE_DOWN, ACTION_DOWN},
    {SDL_SCANCODE_LEFT, ACTION_LEFT},      {SDL_SCANCODE_RIGHT, ACTION_RIGHT},
    {SDL_SCANCODE_RETURN, ACTION_PRIMARY},
};

Codes bindings_codes(Settings const *settings, Device device) {
  bool const keyboard = device == DEVICE_KEYBOARD;
  Codes result = keyboard ? DEFAULT_KEYS : DEFAULT_BUTTONS;
  int const *chosen = keyboard ? settings->keys : settings->buttons;
  for (int action = 0; action < ACTION_COUNT; action++) {
    if (chosen[action] != 0) {
      result.codes[action] = chosen[action];
    }
  }
  return result;
}

void bindings_assign(Settings *settings, Captured captured) {
  Codes const current = bindings_codes(settings, captured.device);
  int *chosen = captured.device == DEVICE_KEYBOARD ? settings->keys : settings->buttons;
  for (int action = 0; action < ACTION_COUNT; action++) {
    if (current.codes[action] == captured.code && action != captured.action) {
      chosen[action] = current.codes[captured.action];
    }
  }
  chosen[captured.action] = captured.code;
}

bool bindings_have_conflict(Settings const *settings, Device device) {
  Codes const current = bindings_codes(settings, device);
  for (int first = 0; first < ACTION_COUNT; first++) {
    for (int second = first + 1; second < ACTION_COUNT; second++) {
      if (current.codes[first] == current.codes[second]) {
        return true;
      }
    }
  }
  return false;
}

int find_action(Codes const *codes, int code) {
  for (int action = 0; action < ACTION_COUNT; action++) {
    if (codes->codes[action] == code) {
      return action;
    }
  }
  return -1;
}

int find_key_action(Codes const *codes, SDL_Scancode code) {
  int const action = find_action(codes, (int)code);
  if (action >= 0) {
    return action;
  }
  for (usize index = 0; index < SDL_arraysize(EXTRA_KEYS); index++) {
    if (EXTRA_KEYS[index].code == code) {
      return EXTRA_KEYS[index].action;
    }
  }
  return -1;
}
