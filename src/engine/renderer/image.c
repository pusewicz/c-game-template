#include "base/types.h"
#include "engine/renderer/renderer.h"

bool image_decode(Bytes png, Image *image) {
  SDL_Surface *decoded = SDL_LoadPNG_IO(SDL_IOFromConstMem(png.data, png.count), true);
  if (decoded == nullptr) {
    return renderer_report("Cannot read a PNG picture");
  }
  SDL_Surface *surface = SDL_ConvertSurface(decoded, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(decoded);
  if (surface == nullptr) {
    return renderer_report("Cannot convert a PNG picture");
  }
  usize const width = (usize)surface->w;
  usize const count = width * (usize)surface->h;
  Pixel *pixels = SDL_calloc(count, sizeof *pixels);
  GUARD(pixels != nullptr);
  u8 const *source = surface->pixels;
  for (int row = 0; row < surface->h; row++) {
    SDL_memcpy(&pixels[width * (usize)row], &source[(usize)surface->pitch * (usize)row],
               width * sizeof *pixels);
  }
  *image = (Image){.size = {surface->w, surface->h}, .count = count, .pixels = pixels};
  SDL_DestroySurface(surface);
  return true;
}

bool image_save(Image const *image, char const *path) {
  int const pitch = image->size.x * (int)sizeof(Pixel);
  SDL_Surface *surface = SDL_CreateSurfaceFrom(image->size.x, image->size.y, SDL_PIXELFORMAT_RGBA32,
                                               image->pixels, pitch);
  bool const saved = surface != nullptr && SDL_SavePNG(surface, path);
  SDL_DestroySurface(surface);
  return saved || renderer_report("Cannot save the picture");
}

void image_free(Image *image) {
  SDL_free(image->pixels);
  *image = (Image){};
}
