#include "view/atlas.h"

#include "base/types.h"

static u8 const ATLAS[] = {
#embed "atlas.png"
};

Bytes atlas_file(void) {
  return (Bytes){.count = sizeof ATLAS, .data = ATLAS};
}

static Vec2 tile_source(Tile tile) {
  return (Vec2){(f32)tile * TILE_EXTENT.x, 0};
}

void draw_tile(Frame *frame, Tile tile, Vec2 position, Color color) {
  Sprite const sprite = {
      .position = position,
      .size = TILE_EXTENT,
      .source = tile_source(tile),
      .extent = TILE_EXTENT,
      .color = color,
  };
  picture_sprite(&frame->picture, sprite);
}

void draw_tile_mirrored(Frame *frame, Tile tile, Vec2 position, Color color) {
  Vec2 const source = tile_source(tile);
  Sprite const sprite = {
      .position = position,
      .size = TILE_EXTENT,
      .source = {source.x + TILE_EXTENT.x, source.y},
      .extent = {-TILE_EXTENT.x, TILE_EXTENT.y},
      .color = color,
  };
  picture_sprite(&frame->picture, sprite);
}

void draw_box(Frame *frame, Vec2 position, Vec2 size, Color color) {
  Sprite const sprite = {
      .position = position,
      .size = size,
      .source = SOLID_SOURCE,
      .extent = {1, 1},
      .color = color,
  };
  picture_sprite(&frame->picture, sprite);
}
