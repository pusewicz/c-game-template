#pragma once

#include "passes/sprite.h"

// GAME: add your passes here and in the procedures below. passes_draw is the list, in the order of
// drawing.
typedef struct {
  SDL_GPUTexture *picture;
  Int2 picture_size;
  Sprite_Pass sprites;
} Passes;

[[nodiscard]] bool passes_init(Passes *passes, Renderer *base);
[[nodiscard]] bool passes_load(Passes *passes, Renderer *base, Picture_Assets assets);
void passes_destroy(Passes *passes, Renderer *base);
[[nodiscard]] bool passes_draw(Passes *passes, Renderer *base, Target *target,
                               Picture const *picture);
