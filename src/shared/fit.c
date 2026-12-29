#include "shared/fit.h"

#include "base/types.h"

typedef struct {
  int source;
  int source_size;
  int output;
  int output_size;
} Fit_Axis;

int fit_steps(Int2 picture, Int2 output) {
  return int_max(int_min(output.x / picture.x, output.y / picture.y), 1);
}

static Fit_Axis fit_axis(int picture, int output, int steps) {
  int const size = picture * steps;
  int const start = (output - size) / 2;
  if (start < 0) {
    return (Fit_Axis){.source = -start, .source_size = output, .output = 0, .output_size = output};
  }
  return (Fit_Axis){.source = 0, .source_size = picture, .output = start, .output_size = size};
}

Fit fit_whole_steps(Int2 picture, Int2 output) {
  int const steps = fit_steps(picture, output);
  Fit_Axis const x = fit_axis(picture.x, output.x, steps);
  Fit_Axis const y = fit_axis(picture.y, output.y, steps);
  return (Fit){
      .source = {x.source, y.source},
      .source_size = {x.source_size, y.source_size},
      .output = {x.output, y.output},
      .output_size = {x.output_size, y.output_size},
  };
}

int canvas_scale(Picture_Layout layout, Int2 output) {
  return layout.scale * fit_steps(layout.pixels, output);
}

// GAME: if your game has a mouse, give the position of each SDL mouse event to this procedure.
Canvas_Point window_to_canvas(Vec2 point, f32 density, Int2 output, Picture_Layout layout) {
  Fit const fit = fit_whole_steps(layout.pixels, output);
  f32 const steps = (f32)fit_steps(layout.pixels, output);
  Vec2 const offset = vec2_subtract(vec2_scale(point, density), vec2_from(fit.output));
  Vec2 const picture = vec2_add(vec2_divide(offset, steps), vec2_from(fit.source));
  Vec2 const canvas = vec2_divide(picture, (f32)layout.scale);
  Vec2 const size = vec2_from(layout.canvas);
  bool const inside = canvas.x >= 0 && canvas.y >= 0 && canvas.x < size.x && canvas.y < size.y;
  return (Canvas_Point){canvas, inside};
}
