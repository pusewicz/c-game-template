#pragma once

#include "engine/platform/platform.h"

enum {
  BUTTON_OFFSET = 1
};

typedef struct {
  Int2 position;
  Int2 size;
} Area;

typedef struct {
  Int2 minimum;
  Int2 size;
  bool move;
  Int2 target;
} Placement;

typedef struct {
  bool same_display;
  bool content_changed;
} Display_Change;

[[nodiscard]] char const *dpi_awareness(void);

[[nodiscard]] Int2 display_first_size(Int2 wanted, Window_Scale const *scale, Int2 available);
[[nodiscard]] Int2 display_smallest_size(Int2 minimum, Window_Scale const *scale, Int2 available);
[[nodiscard]] Placement display_placement(Int2 minimum, Window_Scale const *scale, Area window,
                                          Area usable, Display_Change change);
[[nodiscard]] bool display_start(Window *window, Int2 wanted, Int2 minimum);
void display_follow(Window *window);

[[nodiscard]] int find_action(Codes const *codes, int code);
[[nodiscard]] int find_key_action(Codes const *codes, SDL_Scancode code);
[[nodiscard]] char const *button_name(SDL_GamepadType type, SDL_GamepadButton button);

[[nodiscard]] Vec2 stick_position(Vec2 raw);
void input_handle_event(Window *window, SDL_Event const *event);
void input_move_stick(Window *window, Vec2 raw);
void input_poll_gamepad(Window *window);
void poll_events(Window *window);
