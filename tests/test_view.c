#include <SDL3/SDL.h>

#include "base/types.h"
#include "engine/renderer/renderer.h"
#include "view/atlas.h"
#include "view/font.h"
#include "view/sounds.h"
#include "view/text.h"
#include "view_fixture.h"

static void press_all(Fixture *fixture, usize count, Action const actions[]) {
  for (usize index = 0; index < count; index++) {
    fixture_press(fixture, actions[index]);
  }
}

#define PRESS(fixture, ...)                                                                        \
  press_all(fixture, sizeof((Action[]){__VA_ARGS__}) / sizeof(Action), (Action[]){__VA_ARGS__})

static Sprite last_sprite(Fixture const *fixture) {
  GUARD(fixture->frame.picture.sprite_count > 0);
  return fixture->frame.picture.sprites[fixture->frame.picture.sprite_count - 1];
}

static int count_mark(char const *text, char mark) {
  int count = 0;
  for (; *text != '\0'; text++) {
    count += *text == mark;
  }
  return count;
}

static void test_one_press_makes_one_beep(void) {
  Fixture *fixture = fixture_create();
  fixture_step(fixture, (View_Input){});
  GUARD(fixture->frame.sound_count == 0);
  game_step(&fixture->rules, (Input){.pressed = action_bit(ACTION_PRIMARY)});
  fixture_step(fixture, (View_Input){});
  GUARD(fixture->frame.sound_count == 1);
  GUARD(fixture->frame.sounds[0].sound == SOUND_BEEP);
  fixture_step(fixture, (View_Input){});
  GUARD(fixture->frame.sound_count == 0);
  free(fixture);
}

static void test_the_whole_font_draws_inside_the_atlas(void) {
  Fixture *fixture = fixture_create();
  draw_text(&fixture->frame, " ~", (Vec2){}, WHITE);
  GUARD(vec2_equal(last_sprite(fixture).source, (Vec2){240, 40}));
  draw_text(&fixture->frame, "△", (Vec2){}, WHITE);
  GUARD(vec2_equal(last_sprite(fixture).source, (Vec2){120, 136}));
  GUARD(text_width("aßc") == 18);
  free(fixture);
}

static bool glyph_is_visible(Image const *atlas, int glyph) {
  Int2 const extent = {(int)GLYPH_EXTENT.x, (int)GLYPH_EXTENT.y};
  int const left = glyph % GLYPH_COLUMNS * extent.x;
  int const top = (int)GLYPH_ORIGIN.y + glyph / GLYPH_COLUMNS * extent.y;
  GUARD(left + extent.x <= atlas->size.x && top + extent.y <= atlas->size.y);
  for (int row = top; row < top + extent.y; row++) {
    for (int column = left; column < left + extent.x; column++) {
      if (atlas->pixels[row * atlas->size.x + column].a > 0) {
        return true;
      }
    }
  }
  return false;
}

static void test_the_atlas_and_the_font_have_the_same_letters(void) {
  Image atlas;
  GUARD(image_decode(atlas_file(), &atlas));
  int const space = font_glyph(' ');
  int const fixed_space = font_glyph(0xa0);
  for (int glyph = 0; glyph < font_glyph_count(); glyph++) {
    bool const blank = glyph == space || glyph == fixed_space;
    GUARD(glyph_is_visible(&atlas, glyph) != blank);
  }
  GUARD(!glyph_is_visible(&atlas, font_glyph_count()));
  GUARD(font_has("Łódź, Čeština, Français, Ñandú, Þór, “…” – € ← ↑ → ↓"));
  GUARD(!font_has("Ж"));
  image_free(&atlas);
}

static void test_each_language_has_all_texts_and_the_font_has_their_letters(void) {
  for (int language = 0; language < LANGUAGE_COUNT; language++) {
    for (int id = 0; id < TEXT_COUNT; id++) {
      char const *text = text_get((Language)language, (Text)id);
      char const *english = text_get(LANGUAGE_ENGLISH, (Text)id);
      GUARD(text != nullptr && text[0] != '\0');
      GUARD(font_has(text));
      GUARD(count_mark(text, '%') == count_mark(english, '%'));
      GUARD(count_mark(text, '@') == count_mark(english, '@'));
      GUARD(text_width(text) <= 180);
    }
  }
}

static void test_the_menu_pauses_and_changes_the_settings(void) {
  Fixture *fixture = fixture_create();
  fixture_step(fixture, (View_Input){});
  GUARD(!fixture->frame.paused);
  fixture_press(fixture, ACTION_MENU);
  GUARD(fixture->frame.paused);
  PRESS(fixture, ACTION_DOWN, ACTION_PRIMARY, ACTION_LEFT);
  GUARD(fixture->settings.volumes[VOLUME_MASTER] == 7);
  PRESS(fixture, ACTION_UP, ACTION_UP, ACTION_RIGHT);
  GUARD(fixture->settings.language == LANGUAGE_GERMAN);
  PRESS(fixture, ACTION_MENU, ACTION_MENU);
  GUARD(!fixture->frame.paused);
  PRESS(fixture, ACTION_MENU, ACTION_UP, ACTION_PRIMARY);
  GUARD(fixture->frame.quit);
  free(fixture);
}

static void test_the_menu_asks_for_a_new_key(void) {
  Fixture *fixture = fixture_create();
  PRESS(fixture, ACTION_MENU, ACTION_DOWN, ACTION_DOWN, ACTION_PRIMARY, ACTION_DOWN,
        ACTION_PRIMARY);
  GUARD(fixture->frame.capturing);
  GUARD(fixture->frame.capture == ACTION_DOWN);
  fixture_step(fixture, (View_Input){.captured = true});
  GUARD(!fixture->frame.capturing);
  fixture->settings.keys[ACTION_UP] = 5;
  PRESS(fixture, ACTION_UP, ACTION_UP, ACTION_UP, ACTION_PRIMARY);
  for (int action = 0; action < ACTION_COUNT; action++) {
    GUARD(fixture->settings.keys[action] == 0);
  }
  free(fixture);
}

static void test_an_interruption_opens_the_menu(void) {
  Fixture *fixture = fixture_create();
  fixture_step(fixture, (View_Input){.interrupted = true});
  GUARD(fixture->frame.paused);
  GUARD(fixture->frame.sound_count == 0);
  free(fixture);
}

static void test_a_missing_letter_in_a_key_name_selects_the_position_name(void) {
  Prompt const prompt = {.name = "Щ", .position_name = "O"};
  GUARD(SDL_strcmp(prompt_text(&prompt), "O") == 0);
}

static void test_a_mirrored_tile_reads_the_same_place_from_the_right(void) {
  Fixture *fixture = fixture_create();
  draw_tile(&fixture->frame, TILE_SQUARE, (Vec2){3, 4}, WHITE);
  draw_tile_mirrored(&fixture->frame, TILE_SQUARE, (Vec2){3, 4}, WHITE);
  Sprite const plain = fixture->frame.picture.sprites[0];
  Sprite const mirrored = fixture->frame.picture.sprites[1];
  GUARD(vec2_equal(mirrored.position, plain.position));
  GUARD(vec2_equal(mirrored.size, plain.size));
  GUARD(vec2_equal(mirrored.source, vec2_add(plain.source, (Vec2){TILE_EXTENT.x, 0})));
  GUARD(vec2_equal(mirrored.extent, vec2_multiply(plain.extent, (Vec2){-1, 1})));
  free(fixture);
}

static bool tile_is_visible(Image const *atlas, int tile) {
  int const extent = (int)TILE_EXTENT.x;
  int const left = tile * extent;
  if (left + extent > atlas->size.x) {
    return false;
  }
  for (int row = 0; row < extent; row++) {
    for (int column = left; column < left + extent; column++) {
      if (atlas->pixels[row * atlas->size.x + column].a > 0) {
        return true;
      }
    }
  }
  return false;
}

static void test_each_tile_is_in_the_atlas(void) {
  Image atlas;
  GUARD(image_decode(atlas_file(), &atlas));
  for (int tile = 0; tile < TILE_COUNT; tile++) {
    GUARD(tile_is_visible(&atlas, tile));
  }
  image_free(&atlas);
}

int main(void) {
  test_one_press_makes_one_beep();
  test_the_whole_font_draws_inside_the_atlas();
  test_the_atlas_and_the_font_have_the_same_letters();
  test_each_language_has_all_texts_and_the_font_has_their_letters();
  test_the_menu_pauses_and_changes_the_settings();
  test_the_menu_asks_for_a_new_key();
  test_an_interruption_opens_the_menu();
  test_a_missing_letter_in_a_key_name_selects_the_position_name();
  test_a_mirrored_tile_reads_the_same_place_from_the_right();
  test_each_tile_is_in_the_atlas();
  return 0;
}
