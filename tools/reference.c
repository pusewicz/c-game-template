#include <SDL3/SDL.h>
#include <stdio.h>

#include "base/types.h"
#include "engine/cleanup.h"
#include "engine/renderer/renderer.h"

enum {
  TOLERANCE = 2
};

[[nodiscard]] static bool load(char const *path, Image *image) {
  usize size = 0;
  FREE_LATER void *data = SDL_LoadFile(path, &size);
  if (data == nullptr) {
    (void)printf("Cannot read %s: %s\n", path, SDL_GetError());
    return false;
  }
  return image_decode((Bytes){.count = size, .data = data}, image);
}

[[nodiscard]] static bool near(Pixel a, Pixel b) {
  return SDL_abs(a.r - b.r) <= TOLERANCE && SDL_abs(a.g - b.g) <= TOLERANCE &&
         SDL_abs(a.b - b.b) <= TOLERANCE && SDL_abs(a.a - b.a) <= TOLERANCE;
}

[[nodiscard]] static bool compare(Image const *expected, Image *actual, char const *difference) {
  if (!int2_equal(expected->size, actual->size)) {
    (void)printf("The size is %dx%d, not %dx%d\n", actual->size.x, actual->size.y, expected->size.x,
                 expected->size.y);
    return false;
  }
  usize different = 0;
  for (usize index = 0; index < actual->count; index++) {
    Pixel *pixel = &actual->pixels[index];
    if (near(*pixel, expected->pixels[index])) {
      *pixel = (Pixel){pixel->r / 4, pixel->g / 4, pixel->b / 4, 255};
    } else {
      *pixel = (Pixel){255, 0, 255, 255};
      different += 1;
    }
  }
  if (different > 0) {
    (void)printf("%zu of %zu pixels are different\n", different, actual->count);
    (void)image_save(actual, difference);
  }
  return different == 0;
}

int main(int argc, char *argv[]) {
  if (argc != 4) {
    (void)printf("Give the expected picture, the actual picture and the path of the difference\n");
    return 1;
  }
  Image expected = {};
  Image actual = {};
  bool const equal =
      load(argv[1], &expected) && load(argv[2], &actual) && compare(&expected, &actual, argv[3]);
  image_free(&expected);
  image_free(&actual);
  return equal ? 0 : 1;
}
