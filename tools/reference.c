#include <SDL3/SDL.h>
#include <stdio.h>

#include "base/slice.h"
#include "base/types.h"

DEFINE_SLICE(Colors, u8);

enum {
  COLOR_BYTES = 4,
  TOLERANCE = 2
};

static SDL_Surface *load(char const *path) {
  SDL_Surface *file = SDL_LoadPNG(path);
  if (file == nullptr) {
    (void)printf("Cannot read %s: %s\n", path, SDL_GetError());
    return nullptr;
  }
  SDL_Surface *surface = SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(file);
  GUARD(surface != nullptr && surface->pitch == surface->w * COLOR_BYTES);
  return surface;
}

static Colors colors_of(SDL_Surface const *surface) {
  return (Colors){.count = (usize)surface->pitch * (usize)surface->h, .data = surface->pixels};
}

[[nodiscard]] static bool near(Colors a, Colors b) {
  for (usize index = 0; index < COLOR_BYTES; index++) {
    if (SDL_abs(slice_at(a, index) - slice_at(b, index)) > TOLERANCE) {
      return false;
    }
  }
  return true;
}

static void mark(Colors color, bool equal) {
  slice_at(color, 0) = equal ? slice_at(color, 0) / 4 : 255;
  slice_at(color, 1) = equal ? slice_at(color, 1) / 4 : 0;
  slice_at(color, 2) = equal ? slice_at(color, 2) / 4 : 255;
  slice_at(color, 3) = 255;
}

[[nodiscard]] static bool compare(SDL_Surface const *expected, SDL_Surface *actual,
                                  char const *difference) {
  if (expected->w != actual->w || expected->h != actual->h) {
    (void)printf("The size is %dx%d, not %dx%d\n", actual->w, actual->h, expected->w, expected->h);
    return false;
  }
  Colors const wanted = colors_of(expected);
  Colors const found = colors_of(actual);
  usize different = 0;
  for (usize start = 0; start < found.count; start += COLOR_BYTES) {
    Colors const color = slice_range(found, start, start + COLOR_BYTES);
    bool const equal = near(slice_range(wanted, start, start + COLOR_BYTES), color);
    different += equal ? 0 : 1;
    mark(color, equal);
  }
  if (different > 0) {
    (void)printf("%zu of %zu pixels are different\n", different, found.count / COLOR_BYTES);
    if (!SDL_SavePNG(actual, difference)) {
      (void)printf("Cannot write %s: %s\n", difference, SDL_GetError());
    }
  }
  return different == 0;
}

int main(int argc, char *argv[]) {
  if (argc != 4) {
    (void)printf("Give the expected picture, the actual picture and the path of the difference\n");
    return 1;
  }
  SDL_Surface *expected = load(argv[1]);
  SDL_Surface *actual = load(argv[2]);
  bool const equal = expected != nullptr && actual != nullptr && compare(expected, actual, argv[3]);
  SDL_DestroySurface(expected);
  SDL_DestroySurface(actual);
  return equal ? 0 : 1;
}
