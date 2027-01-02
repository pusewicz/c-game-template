#pragma once

#include <SDL3/SDL.h>

#include "base/types.h"
#include "shared/input.h"
#include "shared/settings.h"

typedef struct {
  int codes[ACTION_COUNT];
} Codes;

typedef struct {
  Device device;
  Action action;
  int code;
} Captured;

typedef struct {
  Input input;
  Device device;
  bool has_captured;
  Captured captured;
  bool full_screen_changed;
  bool full_screen;
  bool interrupted;
} WindowInput;

typedef struct {
  Actions held[DEVICE_COUNT];
  Vec2 stick;
  Actions stick_held;
} DeviceState;

typedef struct {
  char const *title;
  char const *id;
  char const *version;
  Int2 size;
  Int2 minimum;
} WindowDesc;

typedef struct Window Window;

typedef struct {
  void *user_data;
  bool (*start)(void *user_data, Window *window);
  void (*frame)(void *user_data, Window *window);
  void (*stop)(void *user_data);
  int (*finish)(void *user_data, bool succeeded);
} Callbacks;

struct Window {
  SDL_Window *handle;
  SDL_Gamepad *gamepad;
  WindowInput input;
  DeviceState devices;
  Codes codes[DEVICE_COUNT];
  bool capturing;
  Action capture;
  bool unfocused;
  bool minimized;
  bool hidden;
  Callbacks callbacks;
  bool quit_requested;
  bool failed;
  Int2 minimum;
  SDL_DisplayID display;
  f32 content_scale;
};

typedef struct {
  Int2 size;
  Int2 pixels;
  f32 density;
  f32 display;
  bool full_screen;
} WindowScale;

typedef struct {
  Prompt prompts[ACTION_COUNT];
} Prompts;

constexpr int KEY_LIMIT = SDL_SCANCODE_COUNT - 1;
constexpr int BUTTON_LIMIT = SDL_GAMEPAD_BUTTON_COUNT;

#ifdef __EMSCRIPTEN__
constexpr bool BROWSER_TIMES_FRAMES = true;
#else
constexpr bool BROWSER_TIMES_FRAMES = false;
#endif

[[nodiscard]] int window_run(Window *window, WindowDesc const *desc, Callbacks callbacks);
void window_quit(Window *window, bool failed);
void window_set_full_screen(Window *window, bool full_screen);
[[nodiscard]] bool window_is_away(Window const *window);
[[nodiscard]] Int2 window_size(Window const *window);
[[nodiscard]] WindowScale window_scale(Window const *window);
[[nodiscard]] bool window_scale_equal(WindowScale const *a, WindowScale const *b);
void window_log_displays(Window const *window);
void platform_log_dpi_awareness(void);
void platform_show_failure(char const *title, char const *message);

[[nodiscard]] WindowInput window_take_input(Window *window);
void window_set_bindings(Window *window, Settings const *settings);
[[nodiscard]] Prompts window_prompts(Window const *window);

[[nodiscard]] Codes bindings_codes(Settings const *settings, Device device);
void bindings_assign(Settings *settings, Captured captured);
[[nodiscard]] bool bindings_have_conflict(Settings const *settings, Device device);
