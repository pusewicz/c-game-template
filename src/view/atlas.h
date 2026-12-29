#pragma once

#include "shared/frame.h"

constexpr Vec2 TILE_EXTENT = {16, 16};
constexpr Vec2 SOLID_SOURCE = {100, 20};
constexpr Color LIGHT = {0.92f, 0.94f, 0.96f, 1};
constexpr Color ACCENT = {1.00f, 0.80f, 0.30f, 1};
constexpr Color DARK = {0.09f, 0.11f, 0.19f, 1};

// GAME: replace the square with the pictures of your atlas, and choose the colors above.
typedef enum Tile {
  TILE_SQUARE,
  TILE_COUNT,
} Tile;

[[nodiscard]] Bytes atlas_file(void);
void draw_tile(Frame *frame, Tile tile, Vec2 position, Color color);
void draw_tile_mirrored(Frame *frame, Tile tile, Vec2 position, Color color);
void draw_box(Frame *frame, Vec2 position, Vec2 size, Color color);
