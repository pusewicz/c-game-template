#include "base/types.h"
#include "host/app.h"

#include "shared/fit.h"

static constexpr u64 DISPLAY_LOG_DELAY = 500 * (u64)SDL_NS_PER_MS;
static constexpr u64 DISPLAY_OPTION_TIME = SDL_NS_PER_SECOND;

static void describe(usize size, char text[], Window_Scale const *scale) {
  Picture_Layout const layout = picture_layout(scale->pixels, PICTURE_KIND);
  SDL_snprintf(text, size,
               "window %dx%d, pixels %dx%d, density %g, display scale %g, canvas %dx%d, picture "
               "scale %d, full screen %s",
               scale->size.x, scale->size.y, scale->pixels.x, scale->pixels.y, (f64)scale->density,
               (f64)scale->display, layout.canvas.x, layout.canvas.y,
               canvas_scale(layout, scale->pixels), scale->full_screen ? "true" : "false");
}

void display_update(App *app, Window *window) {
  Display_Log *state = &app->display;
  u64 const now = SDL_GetTicksNS();
  if (app->options.display && now - app->started > DISPLAY_OPTION_TIME) {
    window_log_displays(window);
    window_quit(window, false);
    state->written = false;
  }
  Window_Scale const scale = window_scale(window);
  bool const changed = !window_scale_equal(&scale, &state->scale);
  if (!changed && state->written) {
    return;
  }
  char text[256];
  describe(sizeof text, text, &scale);
  if (changed) {
    *state = (Display_Log){.scale = scale, .changed = now};
    crash_set_fact("Display", text);
  }
  if (window->quit_requested || now - state->changed > DISPLAY_LOG_DELAY) {
    SDL_Log("Display: %s", text);
    state->written = true;
  }
}
