#include "base/guard.h"
#include "base/types.h"
#include "engine/platform/platform_internal.h"

static constexpr Int2 WANTED = {1280, 720};
static constexpr Int2 MINIMUM = {320, 180};

static void set_bindings(Window *window, Settings const *settings) {
  window_set_bindings(window, settings);
}

static Window fake_window(void) {
  Window window = {};
  Settings const settings = settings_default();
  set_bindings(&window, &settings);
  return window;
}

static void send_key(Window *window, SDL_Scancode code, bool down, SDL_Keymod mod) {
  SDL_Event event = {};
  event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  event.key.scancode = code;
  event.key.down = down;
  event.key.mod = mod;
  input_handle_event(window, &event);
}

static void press_key(Window *window, SDL_Scancode code) {
  send_key(window, code, true, SDL_KMOD_NONE);
}

static void send_button(Window *window, SDL_GamepadButton button) {
  SDL_Event event = {};
  event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
  event.gbutton.button = (u8)button;
  event.gbutton.down = true;
  input_handle_event(window, &event);
}

static void send_window_event(Window *window, SDL_EventType type) {
  SDL_Event event = {};
  event.type = type;
  input_handle_event(window, &event);
}

static void expect_pressed(Window *window, Actions expected) {
  GUARD(window_take_input(window).input.pressed == expected);
}

static void test_the_first_window_fits_the_scale_and_the_display(void) {
  static struct {
    f32 density;
    f32 display;
    Int2 available;
    Int2 size;
    Int2 minimum;
  } const cases[] = {
      {1, 1, {2560, 1360}, {1280, 720}, {320, 180}},
      {1, 1.25f, {1920, 1000}, {1600, 900}, {640, 360}},
      {1, 1.5f, {2560, 1360}, {1920, 1080}, {640, 360}},
      {1, 2, {3840, 2064}, {2560, 1440}, {640, 360}},
      {1, 2, {1920, 990}, {1760, 990}, {640, 360}},
      {2, 2, {1728, 1000}, {1280, 720}, {320, 180}},
      {1, 1, {1920, 1000}, {1280, 720}, {320, 180}},
      {1.5f, 1.5f, {1707, 900}, {1280, 720}, {427, 240}},
      {2, 2, {1920, 1040}, {1280, 720}, {320, 180}},
      {1, 2, {3840, 2100}, {2560, 1440}, {640, 360}},
      {1, 1, {600, 1000}, {600, 338}, {320, 180}},
  };
  for (usize index = 0; index < SDL_arraysize(cases); index++) {
    WindowScale const scale = {.density = cases[index].density, .display = cases[index].display};
    Int2 const available = cases[index].available;
    GUARD(int2_equal(display_first_size(WANTED, &scale, available), cases[index].size));
    Int2 const minimum = display_smallest_size(MINIMUM, &scale, available);
    GUARD(int2_equal(minimum, cases[index].minimum));
  }
}

static bool placements_equal(Placement a, Placement b) {
  return int2_equal(a.minimum, b.minimum) && int2_equal(a.size, b.size) && a.move == b.move &&
         int2_equal(a.target, b.target);
}

static void test_the_window_stays_in_the_display_when_its_scale_changes(void) {
  WindowScale const twice = {.density = 1, .display = 2};
  DisplayChange const both = {.same_display = true, .content_changed = true};
  Area const usable = {{0, 0}, {2560, 1360}};
  Area const large = {{1200, 600}, {2560, 1440}};
  GUARD(placements_equal(display_placement(MINIMUM, &twice, large, usable, both),
                         (Placement){{640, 360}, {2560, 1360}, true, {0, 0}}));
  Area const right = {{1500, 500}, {1280, 720}};
  GUARD(placements_equal(display_placement(MINIMUM, &twice, right, usable, both),
                         (Placement){{640, 360}, {1280, 720}, true, {1280, 500}}));
  DisplayChange const moved = {.same_display = false, .content_changed = true};
  GUARD(!display_placement(MINIMUM, &twice, right, usable, moved).move);
  DisplayChange const same = {.same_display = true, .content_changed = false};
  GUARD(!display_placement(MINIMUM, &twice, right, usable, same).move);
  Area const small = {{-1900, 40}, {400, 200}};
  Area const second = {{-1920, 30}, {1920, 1050}};
  GUARD(placements_equal(display_placement(MINIMUM, &twice, small, second, both),
                         (Placement){{640, 360}, {640, 360}, false, {-1900, 40}}));
}

static void test_a_short_press_between_two_frames_is_not_lost(void) {
  Window window = fake_window();
  press_key(&window, SDL_SCANCODE_SPACE);
  send_key(&window, SDL_SCANCODE_SPACE, false, SDL_KMOD_NONE);
  WindowInput const input = window_take_input(&window);
  GUARD(input.input.pressed == action_bit(ACTION_PRIMARY));
  GUARD(input.input.held == 0);
  expect_pressed(&window, 0);
}

static void test_keys_and_stick_move_with_full_speed_at_most(void) {
  Window window = fake_window();
  press_key(&window, SDL_SCANCODE_D);
  GUARD(vec2_equal(window_take_input(&window).input.move, (Vec2){1, 0}));
  window.devices.stick = (Vec2){1, 0};
  GUARD(vec2_equal(window_take_input(&window).input.move, (Vec2){1, 0}));
}

static void test_system_shortcuts_do_not_play(void) {
  Window window = fake_window();
  send_key(&window, SDL_SCANCODE_W, true, SDL_KMOD_LGUI);
  GUARD(window_take_input(&window).input.held == 0);
}

static void test_a_window_that_is_away_interrupts_the_game(void) {
  Window window = fake_window();
  press_key(&window, SDL_SCANCODE_W);
  send_window_event(&window, SDL_EVENT_WINDOW_FOCUS_LOST);
  WindowInput const input = window_take_input(&window);
  GUARD(input.interrupted);
  GUARD(input.input.held == 0);
  GUARD(window_is_away(&window));
  GUARD(!window_take_input(&window).interrupted);
  send_window_event(&window, SDL_EVENT_WINDOW_FOCUS_GAINED);
  GUARD(!window_is_away(&window));
  send_window_event(&window, SDL_EVENT_WINDOW_MINIMIZED);
  GUARD(window_take_input(&window).interrupted);
  GUARD(window_is_away(&window));
  send_window_event(&window, SDL_EVENT_WINDOW_RESTORED);
  GUARD(!window_is_away(&window));
  send_window_event(&window, SDL_EVENT_WINDOW_HIDDEN);
  GUARD(window_take_input(&window).interrupted);
  GUARD(window_is_away(&window));
  send_window_event(&window, SDL_EVENT_WINDOW_SHOWN);
  GUARD(!window_is_away(&window));
}

static void test_the_stick_has_a_dead_zone_and_presses_one_time(void) {
  GUARD(vec2_equal(stick_position((Vec2){0.1f, 0.1f}), (Vec2){}));
  GUARD(vec2_equal(stick_position((Vec2){0, -1}), (Vec2){0, -1}));
  Window window = fake_window();
  input_move_stick(&window, (Vec2){0, 1});
  expect_pressed(&window, action_bit(ACTION_DOWN));
  input_move_stick(&window, (Vec2){0, 0.9f});
  expect_pressed(&window, 0);
}

static void test_a_captured_key_swaps_with_the_action_that_had_it(void) {
  Window window = fake_window();
  Settings settings = settings_default();
  window.capturing = true;
  window.capture = ACTION_PRIMARY;
  press_key(&window, SDL_SCANCODE_W);
  WindowInput const input = window_take_input(&window);
  GUARD(input.input.pressed == 0);
  GUARD(input.has_captured);
  bindings_assign(&settings, input.captured);
  set_bindings(&window, &settings);
  GUARD(!bindings_have_conflict(&settings, DEVICE_KEYBOARD));
  press_key(&window, SDL_SCANCODE_W);
  expect_pressed(&window, action_bit(ACTION_PRIMARY));
  press_key(&window, SDL_SCANCODE_SPACE);
  expect_pressed(&window, action_bit(ACTION_UP));
  SDL_zeroa(settings.keys);
  set_bindings(&window, &settings);
  press_key(&window, SDL_SCANCODE_SPACE);
  expect_pressed(&window, action_bit(ACTION_PRIMARY));
}

static void test_an_extra_key_works_until_an_action_takes_it(void) {
  Window window = fake_window();
  Settings settings = settings_default();
  press_key(&window, SDL_SCANCODE_RETURN);
  expect_pressed(&window, action_bit(ACTION_PRIMARY));
  bindings_assign(&settings, (Captured){DEVICE_KEYBOARD, ACTION_MENU, SDL_SCANCODE_RETURN});
  set_bindings(&window, &settings);
  press_key(&window, SDL_SCANCODE_RETURN);
  expect_pressed(&window, action_bit(ACTION_MENU));
}

static void expect_button_name(SDL_GamepadType type, SDL_GamepadButton button, char const *name) {
  GUARD(SDL_strcmp(button_name(type, button), name) == 0);
}

static void test_prompts_follow_the_device_and_the_gamepad_type(void) {
  Window window = fake_window();
  press_key(&window, SDL_SCANCODE_H);
  GUARD(SDL_strcmp(window_prompts(&window).prompts[ACTION_PRIMARY].name, "Space") == 0);
  send_button(&window, SDL_GAMEPAD_BUTTON_SOUTH);
  expect_pressed(&window, action_bit(ACTION_PRIMARY));
  GUARD(window.input.device == DEVICE_GAMEPAD);
  GUARD(SDL_strcmp(window_prompts(&window).prompts[ACTION_PRIMARY].name, "Space") != 0);
  expect_button_name(SDL_GAMEPAD_TYPE_XBOXONE, SDL_GAMEPAD_BUTTON_SOUTH, "A");
  expect_button_name(SDL_GAMEPAD_TYPE_PS5, SDL_GAMEPAD_BUTTON_SOUTH, "×");
  expect_button_name(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, SDL_GAMEPAD_BUTTON_SOUTH, "B");
  expect_button_name(SDL_GAMEPAD_TYPE_PS5, SDL_GAMEPAD_BUTTON_START, "Options");
}

static void handle_event(Window *window, SDL_EventType type) {
  SDL_Event event = {};
  event.type = type;
  window_handle_event(window, &event);
}

static void test_events_pause_continue_and_end_the_game(void) {
  Window window = fake_window();
  handle_event(&window, SDL_EVENT_WINDOW_FOCUS_LOST);
  GUARD(window_take_input(&window).interrupted);
  GUARD(window_is_away(&window));
  handle_event(&window, SDL_EVENT_WINDOW_FOCUS_GAINED);
  GUARD(!window_is_away(&window));
  GUARD(window_result(&window) == SDL_APP_CONTINUE);
  handle_event(&window, SDL_EVENT_QUIT);
  GUARD(window_result(&window) == SDL_APP_SUCCESS);
  window_quit(&window, true);
  window_quit(&window, false);
  GUARD(window_result(&window) == SDL_APP_FAILURE);
}

static void test_a_changed_display_waits_for_the_next_frame(void) {
  Window window = fake_window();
  GUARD(!window.display_changed);
  handle_event(&window, SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED);
  GUARD(window.display_changed);
  window.display_changed = false;
  handle_event(&window, SDL_EVENT_WINDOW_RESTORED);
  GUARD(window.display_changed);
}

static void test_a_removed_gamepad_interrupts_the_game(void) {
  Window window = fake_window();
  GUARD(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.naxes = 6;
  desc.nbuttons = 15;
  SDL_JoystickID const id = SDL_AttachVirtualJoystick(&desc);
  GUARD(id != 0);
  SDL_Event event = {};
  event.type = SDL_EVENT_GAMEPAD_ADDED;
  event.gdevice.which = id;
  input_handle_event(&window, &event);
  GUARD(window.gamepad != nullptr);
  send_button(&window, SDL_GAMEPAD_BUTTON_SOUTH);
  GUARD(!window_take_input(&window).interrupted);
  GUARD(SDL_DetachVirtualJoystick(id));
  event.type = SDL_EVENT_GAMEPAD_REMOVED;
  input_handle_event(&window, &event);
  GUARD(window_take_input(&window).interrupted);
  SDL_CloseGamepad(window.gamepad);
  SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

static void test_the_default_keys_and_buttons_are_complete_and_have_no_conflict(void) {
  Settings const settings = settings_default();
  GUARD(!bindings_have_conflict(&settings, DEVICE_KEYBOARD));
  GUARD(!bindings_have_conflict(&settings, DEVICE_GAMEPAD));
  for (int action = 0; action < ACTION_COUNT; action++) {
    GUARD(bindings_codes(&settings, DEVICE_KEYBOARD).codes[action] != 0);
    GUARD(bindings_codes(&settings, DEVICE_GAMEPAD).codes[action] != 0);
  }
}

static void test_each_key_and_button_name_fits_in_a_prompt(void) {
  for (int code = 0; code <= KEY_LIMIT; code++) {
    GUARD(SDL_strlen(SDL_GetScancodeName((SDL_Scancode)code)) <= PROMPT_LIMIT);
  }
  for (int type = 0; type < SDL_GAMEPAD_TYPE_COUNT; type++) {
    for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; button++) {
      char const *name = button_name((SDL_GamepadType)type, (SDL_GamepadButton)button);
      GUARD(SDL_strlen(name) <= PROMPT_LIMIT);
    }
  }
}

int main(void) {
  test_the_first_window_fits_the_scale_and_the_display();
  test_the_window_stays_in_the_display_when_its_scale_changes();
  test_a_short_press_between_two_frames_is_not_lost();
  test_keys_and_stick_move_with_full_speed_at_most();
  test_system_shortcuts_do_not_play();
  test_a_window_that_is_away_interrupts_the_game();
  test_the_stick_has_a_dead_zone_and_presses_one_time();
  test_a_captured_key_swaps_with_the_action_that_had_it();
  test_an_extra_key_works_until_an_action_takes_it();
  test_prompts_follow_the_device_and_the_gamepad_type();
  test_events_pause_continue_and_end_the_game();
  test_a_changed_display_waits_for_the_next_frame();
  test_a_removed_gamepad_interrupts_the_game();
  test_the_default_keys_and_buttons_are_complete_and_have_no_conflict();
  test_each_key_and_button_name_fits_in_a_prompt();
  SDL_Quit();
  return 0;
}
