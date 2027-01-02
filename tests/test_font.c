#include "base/guard.h"
#include "base/types.h"
#include "engine/font/stb_truetype.h"

enum {
  ATLAS_SIZE = 32
};

static constexpr f32 LETTER_HEIGHT = 20;

static u8 const FONT[] = {
#embed "fixtures/square.ttf"
};

static void test_a_letter_gets_its_place_and_pixels_in_the_atlas(void) {
  u8 pixels[ATLAS_SIZE * ATLAS_SIZE] = {};
  stbtt_pack_context context = {};
  stbtt_packedchar letter = {};
  GUARD(stbtt_PackBegin(&context, pixels, ATLAS_SIZE, ATLAS_SIZE, 0, 1, nullptr) == 1);
  GUARD(stbtt_PackFontRange(&context, FONT, 0, LETTER_HEIGHT, 'A', 1, &letter) == 1);
  stbtt_PackEnd(&context);
  GUARD(letter.x1 - letter.x0 == 10 && letter.y1 - letter.y0 == 16);
  GUARD(letter.xadvance == 14);
  int filled = 0;
  for (int index = 0; index < ATLAS_SIZE * ATLAS_SIZE; index++) {
    filled += pixels[index] == 255;
  }
  GUARD(filled == 10 * 16);
}

int main(void) {
  test_a_letter_gets_its_place_and_pixels_in_the_atlas();
  return 0;
}
