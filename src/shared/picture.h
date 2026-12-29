#pragma once

#include "base/bytes.h"
#include "base/types.h"
#include "base/vector.h"

typedef enum Picture_Kind {
  PICTURE_FIXED,
  PICTURE_WINDOW,
  PICTURE_KIND_COUNT,
} Picture_Kind;

// GAME: choose the size of the picture. Fixed is pixel art of this size, Window is the size of the
// window.
constexpr Int2 CANVAS_SMALLEST = {320, 180};
constexpr Picture_Kind PICTURE_KIND = PICTURE_FIXED;
enum {
  MAX_SPRITES = 2048
};

typedef struct {
  Int2 pixels;
  Int2 canvas;
  int scale;
} Picture_Layout;

typedef struct {
  f32 r;
  f32 g;
  f32 b;
  f32 a;
} Color;

constexpr Color WHITE = {1, 1, 1, 1};

typedef struct {
  Vec2 position;
  Vec2 size;
  Vec2 source;
  Vec2 extent;
  Color color;
} Sprite;

// GAME: add the data that your passes need, for example a camera and models.
typedef struct {
  Picture_Layout layout;
  Color background;
  int sprite_count;
  Sprite sprites[MAX_SPRITES];
} Picture;

typedef struct {
  Bytes atlas;
} Picture_Assets;

[[nodiscard]] Picture_Layout picture_layout(Int2 output, Picture_Kind kind);
[[nodiscard]] Vec2 picture_canvas(Picture const *picture);
void picture_clear(Picture *picture, Picture_Layout layout);
void picture_sprite(Picture *picture, Sprite sprite);
