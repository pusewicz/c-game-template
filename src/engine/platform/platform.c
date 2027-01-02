#include "engine/platform/platform.h"

#include "engine/platform/platform_internal.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

void window_quit(Window *window, bool failed) {
  window->quit_requested = true;
  window->failed |= failed;
}

void window_set_full_screen(Window *window, bool full_screen) {
  if (!SDL_SetWindowFullscreen(window->handle, full_screen)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot change the full screen mode: %s",
                SDL_GetError());
  }
}

bool window_is_away(Window const *window) {
  return window->unfocused || window->minimized || window->hidden;
}

Int2 window_size(Window const *window) {
  Int2 size = {};
  SDL_GetWindowSizeInPixels(window->handle, &size.x, &size.y);
  return size;
}

void platform_show_failure(char const *title, char const *message) {
  if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, nullptr)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", message);
  }
}

[[nodiscard]] static bool window_create(Window *window, Window_Desc const *desc) {
  if (!SDL_SetAppMetadata(desc->title, desc->version, desc->id) ||
      !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot start SDL: %s", SDL_GetError());
    return false;
  }
  SDL_WindowFlags const flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE |
                                SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_FILL_DOCUMENT;
  window->handle = SDL_CreateWindow(desc->title, desc->size.x, desc->size.y, flags);
  if (window->handle == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the window: %s", SDL_GetError());
    return false;
  }
  return display_start(window, desc->size, desc->minimum);
}

static void window_destroy(Window *window) {
  SDL_CloseGamepad(window->gamepad);
  SDL_DestroyWindow(window->handle);
  SDL_Quit();
  window->gamepad = nullptr;
  window->handle = nullptr;
}

void poll_events(Window *window) {
  SDL_Event event;
  bool display_changed = false;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
      display_changed = true;
      break;
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      window_quit(window, false);
      break;
    default:
      display_changed |= event.type == SDL_EVENT_WINDOW_RESTORED ||
                         event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN;
      input_handle_event(window, &event);
      break;
    }
  }
  if (display_changed) {
    display_follow(window);
  }
  input_poll_gamepad(window);
}

static void run_frame(Window *window) {
  window->callbacks.frame(window->callbacks.user_data, window);
}

[[nodiscard]] static bool SDLCALL on_event(void *user_data, SDL_Event *event) {
  Window *window = user_data;
  bool const live_resize = event->type == SDL_EVENT_WINDOW_EXPOSED && event->window.data1 != 0;
  bool const last_frame = BROWSER_TIMES_FRAMES && event->type == SDL_EVENT_WINDOW_HIDDEN;
  if (last_frame) {
    input_handle_event(window, event);
  }
  if ((live_resize || last_frame) && !window->quit_requested) {
    run_frame(window);
  }
  return true;
}

[[nodiscard]] static bool loop_start(Window *window) {
  if (!SDL_AddEventWatch(on_event, window)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot watch the events: %s", SDL_GetError());
    return false;
  }
  if (!SDL_ShowWindow(window->handle)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot show the window: %s", SDL_GetError());
    return false;
  }
  return true;
}

[[nodiscard]] static bool loop_step(Window *window) {
  poll_events(window);
  if (!window->quit_requested) {
    run_frame(window);
  }
  return !window->quit_requested;
}

[[nodiscard]] static int window_finish(Window *window, bool started) {
  Callbacks const callbacks = window->callbacks;
  bool const succeeded = started && !window->failed;
  SDL_RemoveEventWatch(on_event, window);
  callbacks.stop(callbacks.user_data);
  window_destroy(window);
  return callbacks.finish(callbacks.user_data, succeeded);
}

#ifdef __EMSCRIPTEN__

static void browser_frame(void *user_data) {
  Window *window = user_data;
  if (!window->quit_requested && loop_step(window)) {
    return;
  }
  emscripten_cancel_main_loop();
  emscripten_force_exit(window_finish(window, true));
}

static void loop_run(Window *window) {
  emscripten_set_main_loop_arg(browser_frame, window, 0, true);
}

#else

static void loop_run(Window *window) {
  while (!window->quit_requested && loop_step(window)) {
  }
}

#endif

int window_run(Window *window, Window_Desc const *desc, Callbacks callbacks) {
  window->callbacks = callbacks;
  if (!window_create(window, desc)) {
    window_destroy(window);
    return callbacks.finish(callbacks.user_data, false);
  }
  bool const started = callbacks.start(callbacks.user_data, window) && loop_start(window);
  if (started) {
    loop_run(window);
  }
  return window_finish(window, started);
}
