#pragma once

#include "engine/renderer/renderer.h"
#include "shared/picture.h"

typedef struct {
  SDL_GPUGraphicsPipeline *pipeline;
  SDL_GPUSampler *sampler;
  SDL_GPUTexture *atlas;
  Stream vertices;
} Sprite_Pass;

[[nodiscard]] bool sprite_pass_init(Sprite_Pass *pass, Renderer *base);
[[nodiscard]] bool sprite_pass_load(Sprite_Pass *pass, Renderer *base, Bytes atlas);
void sprite_pass_destroy(Sprite_Pass *pass, Renderer *base);
[[nodiscard]] bool sprite_pass_draw(Sprite_Pass *pass, Renderer *base,
                                    SDL_GPUCommandBuffer *commands, SDL_GPUTexture *output,
                                    Picture const *picture, SDL_GPULoadOp load_op);
