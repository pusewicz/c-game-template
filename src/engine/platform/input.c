#include "base/types.h"
#include "engine/platform/platform_internal.h"

static constexpr f32 STICK_DEAD_ZONE = 0.2f;
static constexpr f32 STICK_PRESS = 0.5f;
static constexpr f32 AXIS_RANGE = 32767;

static Vec2 move_direction(Actions held, Vec2 stick) {
  Vec2 move = stick;
  move.x += (f32)actions_have(held, ACTION_RIGHT) - (f32)actions_have(held, ACTION_LEFT);
  move.y += (f32)actions_have(held, ACTION_DOWN) - (f32)actions_have(held, ACTION_UP);
  f32 const length = vec2_length(move);
  return length > 1 ? vec2_divide(move, length) : move;
}

Window_Input window_take_input(Window *window) {
  Device_State const *devices = &window->devices;
  Window_Input input = window->input;
  input.input.held = devices->held[DEVICE_KEYBOARD] | devices->held[DEVICE_GAMEPAD];
  input.input.move = move_direction(input.input.held, devices->stick);
  window->input = (Window_Input){.device = input.device};
  return input;
}

void window_set_bindings(Window *window, Settings const *settings) {
  window->codes[DEVICE_KEYBOARD] = bindings_codes(settings, DEVICE_KEYBOARD);
  window->codes[DEVICE_GAMEPAD] = bindings_codes(settings, DEVICE_GAMEPAD);
  window->devices = (Device_State){};
}

Vec2 stick_position(Vec2 raw) {
  f32 const length = vec2_length(raw);
  if (length < STICK_DEAD_ZONE) {
    return (Vec2){};
  }
  f32 const strength = float_min((length - STICK_DEAD_ZONE) / (1 - STICK_DEAD_ZONE), 1);
  return vec2_scale(vec2_divide(raw, length), strength);
}

void input_move_stick(Window *window, Vec2 raw) {
  Device_State *devices = &window->devices;
  devices->stick = stick_position(raw);
  if (devices->stick.x != 0 || devices->stick.y != 0) {
    window->input.device = DEVICE_GAMEPAD;
  }
  Actions held = 0;
  if (devices->stick.x < -STICK_PRESS) {
    held |= action_bit(ACTION_LEFT);
  }
  if (devices->stick.x > STICK_PRESS) {
    held |= action_bit(ACTION_RIGHT);
  }
  if (devices->stick.y < -STICK_PRESS) {
    held |= action_bit(ACTION_UP);
  }
  if (devices->stick.y > STICK_PRESS) {
    held |= action_bit(ACTION_DOWN);
  }
  window->input.input.pressed |= held & ~devices->stick_held;
  devices->stick_held = held;
}

void input_poll_gamepad(Window *window) {
  if (window->gamepad == nullptr || window->unfocused) {
    return;
  }
  Vec2 const raw = {
      (f32)SDL_GetGamepadAxis(window->gamepad, SDL_GAMEPAD_AXIS_LEFTX) / AXIS_RANGE,
      (f32)SDL_GetGamepadAxis(window->gamepad, SDL_GAMEPAD_AXIS_LEFTY) / AXIS_RANGE,
  };
  input_move_stick(window, raw);
}

static void handle_code(Window *window, Device device, int code, int action, bool down) {
  if (down) {
    window->input.device = device;
    if (window->capturing) {
      window->input.has_captured = true;
      window->input.captured = (Captured){device, window->capture, code};
      window->capturing = false;
      return;
    }
  }
  if (action < 0) {
    return;
  }
  Actions const bit = action_bit((Action)action);
  if (down) {
    window->devices.held[device] |= bit;
    window->input.input.pressed |= bit;
  } else {
    window->devices.held[device] &= ~bit;
  }
}

static void handle_key(Window *window, SDL_KeyboardEvent const *event) {
  if (event->repeat || (event->down && (event->mod & SDL_KMOD_GUI) != 0)) {
    return;
  }
  int const action = find_key_action(&window->codes[DEVICE_KEYBOARD], event->scancode);
  handle_code(window, DEVICE_KEYBOARD, (int)event->scancode, action, event->down);
}

static void handle_button(Window *window, SDL_GamepadButtonEvent const *event) {
  int const code = event->button + BUTTON_OFFSET;
  int const action = find_action(&window->codes[DEVICE_GAMEPAD], code);
  handle_code(window, DEVICE_GAMEPAD, code, action, event->down);
}

static void open_first_gamepad(Window *window) {
  int count = 0;
  SDL_JoystickID *gamepads = SDL_GetGamepads(&count);
  if (gamepads != nullptr && count > 0) {
    window->gamepad = SDL_OpenGamepad(gamepads[0]);
  }
  SDL_free(gamepads);
}

static void remove_gamepad(Window *window, SDL_JoystickID id) {
  if (window->gamepad == nullptr || SDL_GetGamepadID(window->gamepad) != id) {
    return;
  }
  SDL_CloseGamepad(window->gamepad);
  window->gamepad = nullptr;
  window->input.interrupted |= window->input.device == DEVICE_GAMEPAD;
  window->devices = (Device_State){};
  open_first_gamepad(window);
}

void input_handle_event(Window *window, SDL_Event const *event) {
  switch (event->type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
    handle_key(window, &event->key);
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP:
    handle_button(window, &event->gbutton);
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    window->devices = (Device_State){};
    window->unfocused = true;
    window->input.interrupted = true;
    break;
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    window->unfocused = false;
    break;
  case SDL_EVENT_WINDOW_MINIMIZED:
    window->minimized = true;
    window->input.interrupted = true;
    break;
  case SDL_EVENT_WINDOW_HIDDEN:
    window->hidden = true;
    window->input.interrupted = true;
    break;
  case SDL_EVENT_WINDOW_SHOWN:
    window->hidden = false;
    break;
  case SDL_EVENT_WINDOW_RESTORED:
  case SDL_EVENT_WINDOW_MAXIMIZED:
    window->minimized = false;
    break;
  case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
  case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
    window->input.full_screen_changed = true;
    window->input.full_screen = event->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
    break;
  case SDL_EVENT_GAMEPAD_ADDED:
    if (window->gamepad == nullptr) {
      window->gamepad = SDL_OpenGamepad(event->gdevice.which);
    }
    break;
  case SDL_EVENT_GAMEPAD_REMOVED:
    remove_gamepad(window, event->gdevice.which);
    break;
  default:
    break;
  }
}
