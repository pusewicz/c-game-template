#include "base/types.h"
#include "engine/platform/platform_internal.h"

static Int2 window_units(Window const *window) {
  Int2 size = {};
  SDL_GetWindowSize(window->handle, &size.x, &size.y);
  return size;
}

Window_Scale window_scale(Window const *window) {
  return (Window_Scale){
      .size = window_units(window),
      .pixels = window_size(window),
      .density = SDL_GetWindowPixelDensity(window->handle),
      .display = SDL_GetWindowDisplayScale(window->handle),
      .full_screen = (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_FULLSCREEN) != 0,
  };
}

bool window_scale_equal(Window_Scale const *a, Window_Scale const *b) {
  return int2_equal(a->size, b->size) && int2_equal(a->pixels, b->pixels) &&
         a->density == b->density && a->display == b->display && a->full_screen == b->full_screen;
}

void platform_log_dpi_awareness(void) {
  char const *awareness = dpi_awareness();
  if (awareness[0] != '\0') {
    SDL_Log("DPI awareness before SDL: %s", awareness);
  }
}

static void log_display(SDL_DisplayID display) {
  SDL_Rect bounds = {};
  SDL_Rect usable = {};
  SDL_GetDisplayBounds(display, &bounds);
  SDL_GetDisplayUsableBounds(display, &usable);
  SDL_Log("Display %u: %dx%d at %d, %d, usable %dx%d at %d, %d, content scale %g", display,
          bounds.w, bounds.h, bounds.x, bounds.y, usable.w, usable.h, usable.x, usable.y,
          (f64)SDL_GetDisplayContentScale(display));
}

void window_log_displays(Window const *window) {
  char const *awareness = dpi_awareness();
  if (awareness[0] != '\0') {
    SDL_Log("DPI awareness now: %s", awareness);
  }
  SDL_Log("Video driver: %s", SDL_GetCurrentVideoDriver());
  Int2 position = {};
  SDL_GetWindowPosition(window->handle, &position.x, &position.y);
  SDL_Log("Window position: %d, %d on display %u", position.x, position.y,
          SDL_GetDisplayForWindow(window->handle));
  int count = 0;
  SDL_DisplayID *displays = SDL_GetDisplays(&count);
  for (int index = 0; index < count; index++) {
    log_display(displays[index]);
  }
  SDL_free(displays);
}

Int2 display_first_size(Int2 wanted, Window_Scale const *scale, Int2 available) {
  Vec2 size = vec2_divide(vec2_scale(vec2_from(wanted), scale->display), scale->density);
  f32 const fit = float_min((f32)available.x / size.x, (f32)available.y / size.y);
  size = vec2_round(vec2_scale(size, float_min(1, fit)));
  return (Int2){(int)size.x, (int)size.y};
}

static int smallest_length(int minimum, Window_Scale const *scale, int available) {
  f32 const steps = SDL_ceilf(scale->display);
  return int_min((int)SDL_ceilf((f32)minimum * steps / scale->density), available);
}

Int2 display_smallest_size(Int2 minimum, Window_Scale const *scale, Int2 available) {
  return (Int2){smallest_length(minimum.x, scale, available.x),
                smallest_length(minimum.y, scale, available.y)};
}

static int keep_inside(int position, int size, int area_position, int area_size) {
  return int_max(int_min(position, area_position + area_size - size), area_position);
}

Placement display_placement(Int2 minimum, Window_Scale const *scale, Area window, Area usable,
                            Display_Change change) {
  Int2 const smallest = display_smallest_size(minimum, scale, usable.size);
  Int2 const size = {int_max(int_min(window.size.x, usable.size.x), smallest.x),
                     int_max(int_min(window.size.y, usable.size.y), smallest.y)};
  Int2 const target = {keep_inside(window.position.x, size.x, usable.position.x, usable.size.x),
                       keep_inside(window.position.y, size.y, usable.position.y, usable.size.y)};
  return (Placement){
      .minimum = smallest,
      .size = size,
      .move = change.same_display && change.content_changed && !int2_equal(target, window.position),
      .target = target,
  };
}

[[nodiscard]] static bool usable_area(Window const *window, Area *area) {
  SDL_Rect usable;
  if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window->handle), &usable)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot read the size of the display: %s",
                 SDL_GetError());
    return false;
  }
  int top = 0;
  int left = 0;
  int bottom = 0;
  int right = 0;
  SDL_GetWindowBordersSize(window->handle, &top, &left, &bottom, &right);
  area->position = (Int2){usable.x + left, usable.y + top};
  area->size = (Int2){usable.w - left - right, usable.h - top - bottom};
  return area->size.x > 0 && area->size.y > 0;
}

bool display_start(Window *window, Int2 wanted, Int2 minimum) {
  Area usable;
  if (!usable_area(window, &usable)) {
    return false;
  }
  Window_Scale const scale = window_scale(window);
  Int2 const size = display_first_size(wanted, &scale, usable.size);
  Int2 const smallest = display_smallest_size(minimum, &scale, usable.size);
  window->minimum = minimum;
  window->display = SDL_GetDisplayForWindow(window->handle);
  window->content_scale = scale.display / scale.density;
  if (!SDL_SetWindowMinimumSize(window->handle, smallest.x, smallest.y) ||
      !SDL_SetWindowSize(window->handle, size.x, size.y)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot set the size of the window: %s",
                 SDL_GetError());
    return false;
  }
  int const center = (int)SDL_WINDOWPOS_CENTERED_DISPLAY(window->display);
  if (!SDL_SetWindowPosition(window->handle, center, center)) {
    SDL_Log("The system places the window: %s", SDL_GetError());
  }
  return true;
}

void display_follow(Window *window) {
  Area usable;
  Window_Scale const scale = window_scale(window);
  SDL_WindowFlags const fixed = SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED;
  if (!usable_area(window, &usable) || scale.density <= 0 ||
      (SDL_GetWindowFlags(window->handle) & fixed) != 0) {
    return;
  }
  Area area = {.size = scale.size};
  SDL_GetWindowPosition(window->handle, &area.position.x, &area.position.y);
  SDL_DisplayID const display = SDL_GetDisplayForWindow(window->handle);
  f32 const content = scale.display / scale.density;
  Display_Change const change = {
      .same_display = display == window->display,
      .content_changed = content != window->content_scale,
  };
  Placement const placement = display_placement(window->minimum, &scale, area, usable, change);
  window->display = display;
  window->content_scale = content;
  bool done = SDL_SetWindowMinimumSize(window->handle, placement.minimum.x, placement.minimum.y);
  if (!int2_equal(placement.size, area.size)) {
    done = SDL_SetWindowSize(window->handle, placement.size.x, placement.size.y) && done;
  }
  if (placement.move) {
    done = SDL_SetWindowPosition(window->handle, placement.target.x, placement.target.y) && done;
  }
  if (!done) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot fit the window to the display: %s",
                SDL_GetError());
  }
}
