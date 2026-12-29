#include "base/types.h"
#include "engine/platform/platform_internal.h"

typedef enum Family {
  FAMILY_XBOX,
  FAMILY_PLAYSTATION,
  FAMILY_NINTENDO,
  FAMILY_COUNT,
} Family;

typedef struct {
  SDL_GamepadButton button;
  char const *names[FAMILY_COUNT];
} Button_Names;

static Button_Names const BUTTON_NAMES[] = {
    {SDL_GAMEPAD_BUTTON_BACK, {"View", "Create", "-"}},
    {SDL_GAMEPAD_BUTTON_START, {"Menu", "Options", "+"}},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, {"LB", "L1", "L"}},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, {"RB", "R1", "R"}},
};

static Family gamepad_family(SDL_GamepadType type) {
  if (type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 ||
      type == SDL_GAMEPAD_TYPE_PS5) {
    return FAMILY_PLAYSTATION;
  }
  if (type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ||
      type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
      type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT ||
      type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR || type == SDL_GAMEPAD_TYPE_GAMECUBE) {
    return FAMILY_NINTENDO;
  }
  return FAMILY_XBOX;
}

char const *button_name(SDL_GamepadType type, SDL_GamepadButton button) {
  switch (SDL_GetGamepadButtonLabelForType(type, button)) {
  case SDL_GAMEPAD_BUTTON_LABEL_A:
    return "A";
  case SDL_GAMEPAD_BUTTON_LABEL_B:
    return "B";
  case SDL_GAMEPAD_BUTTON_LABEL_X:
    return "X";
  case SDL_GAMEPAD_BUTTON_LABEL_Y:
    return "Y";
  case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
    return "×";
  case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
    return "○";
  case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:
    return "□";
  case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:
    return "△";
  case SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN:
    break;
  }
  for (usize index = 0; index < SDL_arraysize(BUTTON_NAMES); index++) {
    if (BUTTON_NAMES[index].button == button) {
      return BUTTON_NAMES[index].names[gamepad_family(type)];
    }
  }
  char const *name = SDL_GetGamepadStringForButton(button);
  return name != nullptr ? name : "";
}

static Prompt make_prompt(char const *name, char const *position_name) {
  Prompt prompt;
  SDL_utf8strlcpy(prompt.name, name, sizeof prompt.name);
  SDL_utf8strlcpy(prompt.position_name, position_name, sizeof prompt.position_name);
  return prompt;
}

Prompts window_prompts(Window const *window) {
  SDL_GamepadType const type =
      window->gamepad != nullptr ? SDL_GetGamepadType(window->gamepad) : SDL_GAMEPAD_TYPE_STANDARD;
  Prompts result = {};
  for (int action = 0; action < ACTION_COUNT; action++) {
    if (window->input.device == DEVICE_GAMEPAD) {
      int const code = window->codes[DEVICE_GAMEPAD].codes[action];
      char const *name = button_name(type, (SDL_GamepadButton)(code - BUTTON_OFFSET));
      result.prompts[action] = make_prompt(name, name);
    } else {
      SDL_Scancode const code = (SDL_Scancode)window->codes[DEVICE_KEYBOARD].codes[action];
      char const *name = SDL_GetKeyName(SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false));
      result.prompts[action] = make_prompt(name, SDL_GetScancodeName(code));
    }
  }
  return result;
}
