#include "engine/platform/platform.h"

#include "engine/platform/platform_internal.h"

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

bool window_open(Window *window, WindowDesc const *desc) {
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

bool window_show(Window *window) {
  if (!SDL_ShowWindow(window->handle)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot show the window: %s", SDL_GetError());
    return false;
  }
  return true;
}

void window_close(Window *window) {
  SDL_CloseGamepad(window->gamepad);
  SDL_DestroyWindow(window->handle);
  window->gamepad = nullptr;
  window->handle = nullptr;
}

void window_handle_event(Window *window, SDL_Event const *event) {
  switch (event->type) {
  case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
  case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    window->display_changed = true;
    break;
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    window_quit(window, false);
    break;
  default:
    window->display_changed |= event->type == SDL_EVENT_WINDOW_RESTORED ||
                               event->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN;
    input_handle_event(window, event);
    break;
  }
}

void window_start_frame(Window *window) {
  if (window->display_changed && SDL_GetGlobalMouseState(nullptr, nullptr) == 0) {
    window->display_changed = false;
    display_follow(window);
  }
  input_poll_gamepad(window);
}

SDL_AppResult window_result(Window const *window) {
  if (!window->quit_requested) {
    return SDL_APP_CONTINUE;
  }
  return window->failed ? SDL_APP_FAILURE : SDL_APP_SUCCESS;
}
