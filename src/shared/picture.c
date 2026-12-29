#include "shared/picture.h"

Picture_Layout picture_layout(Int2 output, Picture_Kind kind) {
  if (kind == PICTURE_FIXED) {
    return (Picture_Layout){.pixels = CANVAS_SMALLEST, .canvas = CANVAS_SMALLEST, .scale = 1};
  }
  Int2 const pixels = {int_max(output.x, CANVAS_SMALLEST.x), int_max(output.y, CANVAS_SMALLEST.y)};
  int const scale = int_min(pixels.x / CANVAS_SMALLEST.x, pixels.y / CANVAS_SMALLEST.y);
  Int2 const canvas = {pixels.x / scale, pixels.y / scale};
  return (Picture_Layout){.pixels = pixels, .canvas = canvas, .scale = scale};
}

Vec2 picture_canvas(Picture const *picture) {
  return vec2_from(picture->layout.canvas);
}

void picture_clear(Picture *picture, Picture_Layout layout) {
  picture->layout = layout;
  picture->background = (Color){0, 0, 0, 1};
  picture->sprite_count = 0;
}

void picture_sprite(Picture *picture, Sprite sprite) {
  GUARD(picture->sprite_count < MAX_SPRITES);
  picture->sprites[picture->sprite_count] = sprite;
  picture->sprite_count += 1;
}
