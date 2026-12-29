#include "passes/passes.h"

#include "shared/fit.h"

bool passes_init(Passes *passes, Renderer *base) {
  return sprite_pass_init(&passes->sprites, base);
}

bool passes_load(Passes *passes, Renderer *base, Picture_Assets assets) {
  return sprite_pass_load(&passes->sprites, base, assets.atlas);
}

void passes_destroy(Passes *passes, Renderer *base) {
  if (base->device == nullptr) {
    return;
  }
  sprite_pass_destroy(&passes->sprites, base);
  SDL_ReleaseGPUTexture(base->device, passes->picture);
  *passes = (Passes){};
}

static SDL_Rect rectangle(Int2 position, Int2 size) {
  return (SDL_Rect){position.x, position.y, size.x, size.y};
}

[[nodiscard]] static bool resize_picture(Passes *passes, Renderer *base, Int2 size) {
  if (int2_equal(passes->picture_size, size)) {
    return true;
  }
  SDL_GPUTextureUsageFlags const usage =
      SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
  SDL_GPUTexture *created = texture_create(base, size, usage, PICTURE_FORMAT);
  if (created == nullptr) {
    return false;
  }
  SDL_ReleaseGPUTexture(base->device, passes->picture);
  passes->picture = created;
  passes->picture_size = size;
  return true;
}

bool passes_draw(Passes *passes, Renderer *base, Target *target, Picture const *picture) {
  if (!resize_picture(passes, base, picture->layout.pixels) ||
      !sprite_pass_draw(&passes->sprites, base, target->commands, passes->picture, picture,
                        SDL_GPU_LOADOP_CLEAR)) {
    return false;
  }
  Fit const fit = fit_whole_steps(passes->picture_size, target->size);
  Color const background = picture->background;
  target_show(target, passes->picture, rectangle(fit.source, fit.source_size),
              rectangle(fit.output, fit.output_size),
              (SDL_FColor){background.r, background.g, background.b, background.a});
  return true;
}
