#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>

#include "base/types.h"
#include "engine/renderer/renderer.h"
#include "game/bot.h"
#include "shared/fit.h"
#include "view/atlas.h"
#include "view/font.h"
#include "view_fixture.h"

enum {
  FAULT_SIZE = 256,
  SMALLEST_TEXT_POINTS = 8,
  SPRITE_FIELDS = 12
};

static constexpr u64 BOT_LIMIT_TICKS = 300 * (u64)TICKS_PER_SECOND;
static constexpr Picture_Layout FIXED_LAYOUT = {CANVAS_SMALLEST, CANVAS_SMALLEST, 1};

static_assert(sizeof(Sprite) == SPRITE_FIELDS * sizeof(f32));

typedef struct {
  char const *name;
  void (*prepare)(Fixture *fixture);
} Scene;

static void prepare_start(Fixture *fixture) {
  (void)fixture;
}

static void prepare_large_counter(Fixture *fixture) {
  fixture->rules.save.count = UINT32_MAX;
}

// GAME: add a scene for each screen and each full display of your game.
static Scene const SCENES[] = {
    {"start", prepare_start},
    {"large counter", prepare_large_counter},
};

static Int2 const OUTPUTS[] = {
    CANVAS_SMALLEST, {1000, 700},  {1280, 720},  {1280, 800},
    {2560, 1440},    {3840, 2160}, {7680, 3240},
};

enum {
  LAYOUT_LIMIT = SDL_arraysize(OUTPUTS) * PICTURE_KIND_COUNT
};

typedef struct {
  int count;
  Picture_Layout layouts[LAYOUT_LIMIT];
} Layouts;

typedef struct {
  Vec2 position;
  Vec2 size;
} Box;

typedef struct {
  int count;
  Box boxes[MAX_SPRITES];
  bool has_hidden;
  Box hidden;
} Texts;

typedef struct {
  Fixture *fixture;
  Picture_Layout layout;
  Vec2 atlas;
  char const *scene;
  Texts texts;
} Check;

static bool boxes_overlap(Box a, Box b) {
  return a.position.x < b.position.x + b.size.x && b.position.x < a.position.x + a.size.x &&
         a.position.y < b.position.y + b.size.y && b.position.y < a.position.y + a.size.y;
}

static bool box_contains(Box outer, Box inner) {
  Vec2 const low = vec2_subtract(inner.position, outer.position);
  Vec2 const high =
      vec2_subtract(vec2_add(outer.position, outer.size), vec2_add(inner.position, inner.size));
  return low.x >= 0 && low.y >= 0 && high.x >= 0 && high.y >= 0;
}

static bool is_glyph(Sprite const *sprite) {
  return vec2_equal(sprite->extent, GLYPH_EXTENT) && sprite->source.y >= GLYPH_ORIGIN.y;
}

static bool colors_equal(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool is_shadow(Picture const *picture, int index, int length) {
  int const next = index + length;
  if (next >= picture->sprite_count) {
    return false;
  }
  Sprite const *first = &picture->sprites[index];
  Sprite const *above = &picture->sprites[next];
  return is_glyph(above) && vec2_equal(above->source, first->source) &&
         vec2_equal(above->position, vec2_subtract(first->position, (Vec2){1, 1}));
}

static int text_length(Picture const *picture, int index) {
  Sprite const *first = &picture->sprites[index];
  int length = 1;
  while (index + length < picture->sprite_count) {
    Sprite const *next = &picture->sprites[index + length];
    Vec2 const offset = {(f32)length * GLYPH_ADVANCE, 0};
    if (!is_glyph(next) || !colors_equal(next->color, first->color) ||
        !vec2_equal(next->position, vec2_add(first->position, offset))) {
      break;
    }
    length += 1;
  }
  return length;
}

static bool cover_texts(Texts *texts, Sprite const *sprite) {
  Box const cover = {sprite->position, sprite->size};
  if (sprite->color.a != 1 || !vec2_equal(sprite->source, SOLID_SOURCE)) {
    return true;
  }
  int kept = 0;
  for (int index = 0; index < texts->count; index++) {
    Box const text = texts->boxes[index];
    if (!boxes_overlap(cover, text)) {
      texts->boxes[kept] = text;
      kept += 1;
    } else if (!box_contains(cover, text)) {
      texts->has_hidden = true;
      texts->hidden = text;
      return false;
    }
  }
  texts->count = kept;
  return true;
}

static void find_texts(Picture const *picture, Texts *texts) {
  texts->count = 0;
  texts->has_hidden = false;
  int index = 0;
  while (index < picture->sprite_count) {
    Sprite const *first = &picture->sprites[index];
    if (!is_glyph(first)) {
      if (!cover_texts(texts, first)) {
        return;
      }
      index += 1;
      continue;
    }
    int const length = text_length(picture, index);
    if (!is_shadow(picture, index, length)) {
      Vec2 const position = {first->position.x + GLYPH_OVERHANG, first->position.y};
      Vec2 const size = {(f32)length * GLYPH_ADVANCE, GLYPH_EXTENT.y};
      texts->boxes[texts->count] = (Box){position, size};
      texts->count += 1;
    }
    index += length;
  }
}

static bool sprite_is_finite(Sprite const *sprite) {
  f32 values[SPRITE_FIELDS];
  SDL_memcpy(values, sprite, sizeof values);
  for (int field = 0; field < SPRITE_FIELDS; field++) {
    if (!isfinite(values[field])) {
      return false;
    }
  }
  return true;
}

static bool sprite_is_in_atlas(Sprite const *sprite, Vec2 atlas) {
  Vec2 const start = sprite->source;
  Vec2 const end = vec2_add(start, sprite->extent);
  Vec2 const low = {float_min(start.x, end.x), float_min(start.y, end.y)};
  Vec2 const high = {float_max(start.x, end.x), float_max(start.y, end.y)};
  return box_contains((Box){.size = atlas}, (Box){low, vec2_subtract(high, low)});
}

static bool sprites_are_correct(Picture const *picture, Vec2 atlas, char fault[FAULT_SIZE]) {
  Box const canvas = {.size = picture_canvas(picture)};
  for (int index = 0; index < picture->sprite_count; index++) {
    Sprite const *sprite = &picture->sprites[index];
    char const *problem = nullptr;
    if (!sprite_is_finite(sprite)) {
      problem = "has a value that is not a number";
    } else if (!box_contains(canvas, (Box){sprite->position, sprite->size})) {
      problem = "is outside the picture";
    } else if (!sprite_is_in_atlas(sprite, atlas)) {
      problem = "is outside the atlas";
    }
    if (problem != nullptr) {
      SDL_snprintf(fault, FAULT_SIZE, "Sprite %d at %g, %g %s", index, (f64)sprite->position.x,
                   (f64)sprite->position.y, problem);
      return false;
    }
  }
  return true;
}

static void find_fault(Picture const *picture, Vec2 atlas, Texts *texts, char fault[FAULT_SIZE]) {
  fault[0] = '\0';
  if (!sprites_are_correct(picture, atlas, fault)) {
    return;
  }
  find_texts(picture, texts);
  if (texts->has_hidden) {
    SDL_snprintf(fault, FAULT_SIZE, "A box hides a part of the text at %g, %g",
                 (f64)texts->hidden.position.x, (f64)texts->hidden.position.y);
    return;
  }
  for (int first = 0; first < texts->count; first++) {
    for (int second = first + 1; second < texts->count; second++) {
      Box const a = texts->boxes[first];
      Box const b = texts->boxes[second];
      if (boxes_overlap(a, b)) {
        SDL_snprintf(fault, FAULT_SIZE, "Two texts overlap, at %g, %g and at %g, %g",
                     (f64)a.position.x, (f64)a.position.y, (f64)b.position.x, (f64)b.position.y);
        return;
      }
    }
  }
}

static Vec2 atlas_size(void) {
  Image atlas;
  GUARD(image_decode(atlas_file(), &atlas));
  Vec2 const size = vec2_from(atlas.size);
  image_free(&atlas);
  return size;
}

static void check_frame(Check *check, Actions pressed, f32 fraction) {
  View_Input input = {
      .seconds = (f32)TICK_SECONDS,
      .tick_fraction = fraction,
      .pressed = pressed,
  };
  for (int action = 0; action < ACTION_COUNT; action++) {
    SDL_memset(input.prompts[action].name, 'W', PROMPT_LIMIT);
  }
  Fixture *fixture = check->fixture;
  fixture_update(fixture, input, check->layout);
  char fault[FAULT_SIZE];
  find_fault(&fixture->frame.picture, check->atlas, &check->texts, fault);
  if (fault[0] != '\0') {
    (void)fprintf(stderr, "%s, language %d, menu page %d, item %d, canvas %dx%d: %s\n",
                  check->scene, fixture->settings.language, (int)fixture->view.menu.page,
                  fixture->view.menu.item, check->layout.canvas.x, check->layout.canvas.y, fault);
  }
  GUARD(fault[0] == '\0');
}

static void check_page(Check *check, Page page) {
  Menu *menu = &check->fixture->view.menu;
  *menu = (Menu){.page = page};
  do {
    check_frame(check, 0, 0);
    if (page == PAGE_CONTROLS && menu->item < ACTION_COUNT) {
      menu->waiting = true;
      check_frame(check, 0, 0);
      menu->waiting = false;
    }
    check_frame(check, action_bit(ACTION_DOWN), 0);
  } while (menu->item != 0);
}

static bool layouts_have(Layouts const *layouts, Picture_Layout layout) {
  for (int index = 0; index < layouts->count; index++) {
    Picture_Layout const other = layouts->layouts[index];
    if (int2_equal(other.pixels, layout.pixels) && int2_equal(other.canvas, layout.canvas) &&
        other.scale == layout.scale) {
      return true;
    }
  }
  return false;
}

static Layouts all_layouts(void) {
  Layouts result = {};
  for (int kind = 0; kind < PICTURE_KIND_COUNT; kind++) {
    for (usize output = 0; output < SDL_arraysize(OUTPUTS); output++) {
      Picture_Layout const layout = picture_layout(OUTPUTS[output], (Picture_Kind)kind);
      if (!layouts_have(&result, layout)) {
        result.layouts[result.count] = layout;
        result.count += 1;
      }
    }
  }
  return result;
}

static Check *check_create(void) {
  Check *check = calloc(1, sizeof *check);
  GUARD(check != nullptr);
  check->atlas = atlas_size();
  return check;
}

static void check_scene(Check *check, Scene const *scene, Language language) {
  check->fixture = fixture_create();
  check->scene = scene->name;
  check->fixture->settings.language = language;
  scene->prepare(check->fixture);
  check_frame(check, 0, 0);
  for (int page = PAGE_CLOSED + 1; page < PAGE_COUNT; page++) {
    check_page(check, (Page)page);
  }
  free(check->fixture);
}

static void test_each_scene_and_menu_page_fits_the_picture(void) {
  Check *check = check_create();
  Layouts const layouts = all_layouts();
  for (usize scene = 0; scene < SDL_arraysize(SCENES); scene++) {
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
      for (int layout = 0; layout < layouts.count; layout++) {
        check->layout = layouts.layouts[layout];
        check_scene(check, &SCENES[scene], (Language)language);
      }
    }
  }
  free(check);
}

static void check_bot_game(Check *check, Language language) {
  check->fixture = fixture_create();
  check->fixture->settings.language = language;
  Game_State *rules = &check->fixture->rules;
  while (!bot_finished(rules) && rules->tick < BOT_LIMIT_TICKS) {
    game_step(rules, bot_input(rules));
    check_frame(check, 0, (f32)(rules->tick % 4) / 4);
  }
  free(check->fixture);
}

static void test_each_tick_of_a_bot_game_fits_the_picture(void) {
  Check *check = check_create();
  check->scene = "bot";
  Layouts const layouts = all_layouts();
  for (int language = 0; language < LANGUAGE_COUNT; language++) {
    for (int layout = 0; layout < layouts.count; layout++) {
      check->layout = layouts.layouts[layout];
      check_bot_game(check, (Language)language);
    }
  }
  free(check);
}

static void test_the_text_is_readable_at_each_display_scale(void) {
  static struct {
    Int2 output;
    f32 scale;
    int text;
  } const cases[] = {
      {{320, 180}, 1, 1},   {{640, 360}, 1.5f, 2},   {{1280, 720}, 1, 4},   {{1280, 800}, 1, 4},
      {{2560, 1440}, 1, 8}, {{2560, 1440}, 1.5f, 8}, {{3840, 2160}, 2, 12}, {{7680, 3240}, 2, 18},
  };
  for (usize index = 0; index < SDL_arraysize(cases); index++) {
    for (int kind = 0; kind < PICTURE_KIND_COUNT; kind++) {
      Int2 const output = cases[index].output;
      int const scale = canvas_scale(picture_layout(output, (Picture_Kind)kind), output);
      GUARD(scale == cases[index].text);
      GUARD((f32)scale * GLYPH_EXTENT.y / cases[index].scale >= (f32)SMALLEST_TEXT_POINTS);
    }
  }
}

static void expect_fault(Check *check, char const *part) {
  char fault[FAULT_SIZE];
  find_fault(&check->fixture->frame.picture, check->atlas, &check->texts, fault);
  bool const expected = part[0] == '\0' ? fault[0] == '\0' : SDL_strstr(fault, part) != nullptr;
  if (!expected) {
    (void)fprintf(stderr, "\"%s\" is not \"%s\"\n", fault, part);
  }
  GUARD(expected);
}

static Frame *start_frame(Check *check) {
  frame_clear(&check->fixture->frame, FIXED_LAYOUT);
  return &check->fixture->frame;
}

static void test_the_check_finds_texts_that_overlap(void) {
  Check *check = check_create();
  check->fixture = fixture_create();
  Frame *frame = start_frame(check);
  draw_text(frame, "First", (Vec2){10, 10}, LIGHT);
  draw_text(frame, "Second", (Vec2){40, 10}, LIGHT);
  draw_text(frame, "Third", (Vec2){10, 22}, LIGHT);
  expect_fault(check, "");
  draw_text(frame, "Fourth", (Vec2){60, 21}, LIGHT);
  expect_fault(check, "Two texts overlap");

  frame = start_frame(check);
  draw_text(frame, "Below", (Vec2){10, 10}, LIGHT);
  draw_box(frame, (Vec2){5, 5}, (Vec2){50, 20}, DARK);
  draw_text(frame, "Above", (Vec2){12, 12}, LIGHT);
  expect_fault(check, "");
  frame = start_frame(check);
  draw_text(frame, "Below", (Vec2){10, 10}, LIGHT);
  draw_box(frame, (Vec2){15, 5}, (Vec2){50, 20}, DARK);
  expect_fault(check, "A box hides a part");
  frame = start_frame(check);
  draw_text(frame, "Below", (Vec2){10, 10}, LIGHT);
  draw_box(frame, (Vec2){5, 5}, (Vec2){50, 20}, (Color){0, 0, 0, 0.5f});
  draw_text(frame, "Above", (Vec2){12, 12}, LIGHT);
  expect_fault(check, "Two texts overlap");
  free(check->fixture);
  free(check);
}

static void test_the_check_finds_wrong_sprites(void) {
  Check *check = check_create();
  check->fixture = fixture_create();
  Vec2 const edge = vec2_from(CANVAS_SMALLEST);
  Vec2 const atlas = check->atlas;
  Vec2 const outside[] = {{-1, 5}, {5, -1}, {edge.x - 9, 5}, {5, edge.y - 9}};
  for (usize index = 0; index < SDL_arraysize(outside); index++) {
    draw_box(start_frame(check), outside[index], (Vec2){10, 10}, LIGHT);
    expect_fault(check, "is outside the picture");
  }
  f32 const values[] = {NAN, INFINITY, -INFINITY};
  for (usize value = 0; value < SDL_arraysize(values); value++) {
    for (usize field = 0; field < SPRITE_FIELDS; field++) {
      Frame *frame = start_frame(check);
      draw_box(frame, (Vec2){5, 5}, (Vec2){10, 10}, LIGHT);
      unsigned char *sprite = (unsigned char *)&frame->picture.sprites[0];
      SDL_memcpy(sprite + field * sizeof(f32), &values[value], sizeof(f32));
      expect_fault(check, "has a value that is not a number");
    }
  }
  Vec2 const sources[] = {{-1, 0}, {0, -1}, {atlas.x - 15, 0}, {0, atlas.y - 15}};
  for (usize index = 0; index < SDL_arraysize(sources); index++) {
    picture_sprite(&start_frame(check)->picture,
                   (Sprite){{5, 5}, {16, 16}, sources[index], {16, 16}, LIGHT});
    expect_fault(check, "is outside the atlas");
  }
  free(check->fixture);
  free(check);
}

int main(void) {
  test_each_scene_and_menu_page_fits_the_picture();
  test_each_tick_of_a_bot_game_fits_the_picture();
  test_the_text_is_readable_at_each_display_scale();
  test_the_check_finds_texts_that_overlap();
  test_the_check_finds_wrong_sprites();
  return 0;
}
