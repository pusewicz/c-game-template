#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/hash.h"
#include "base/real.h"
#include "base/types.h"
#include "shared/fit.h"
#include "shared/frame.h"
#include "shared/save.h"

static constexpr u64 MATH_HASH = 0x258ba9b159bdb2a8;

static bool layouts_equal(Picture_Layout a, Picture_Layout b) {
  return int2_equal(a.pixels, b.pixels) && int2_equal(a.canvas, b.canvas) && a.scale == b.scale;
}

static Int2 enlarged(int factor, int extra) {
  return (Int2){CANVAS_SMALLEST.x * factor + extra, CANVAS_SMALLEST.y * factor + extra};
}

static void test_both_kinds_of_picture_have_room_for_the_smallest_canvas(void) {
  Int2 const smallest = CANVAS_SMALLEST;
  Int2 const outputs[] = {{}, {1, 5000}, enlarged(3, 7), {1000, 900}, {3840, 2160}};
  for (int kind = 0; kind < PICTURE_KIND_COUNT; kind++) {
    GUARD(layouts_equal(picture_layout(smallest, (Picture_Kind)kind),
                        (Picture_Layout){smallest, smallest, 1}));
    for (int index = 0; index < 5; index++) {
      Picture_Layout const layout = picture_layout(outputs[index], (Picture_Kind)kind);
      GUARD(layout.canvas.x >= smallest.x && layout.canvas.y >= smallest.y);
      GUARD(layout.canvas.x == layout.pixels.x / layout.scale);
      GUARD(layout.canvas.y == layout.pixels.y / layout.scale);
    }
  }
  GUARD(int2_equal(picture_layout(enlarged(4, 0), PICTURE_FIXED).pixels, smallest));
  GUARD(int2_equal(picture_layout(enlarged(4, 0), PICTURE_WINDOW).pixels, enlarged(4, 0)));
  GUARD(picture_layout(enlarged(4, 0), PICTURE_WINDOW).scale == 4);
}

static void expect_fit(Int2 output, Fit expected) {
  Fit const fit = fit_whole_steps((Int2){320, 180}, output);
  GUARD(int2_equal(fit.source, expected.source));
  GUARD(int2_equal(fit.source_size, expected.source_size));
  GUARD(int2_equal(fit.output, expected.output));
  GUARD(int2_equal(fit.output_size, expected.output_size));
}

static void test_the_picture_grows_in_whole_steps(void) {
  Int2 const size = {320, 180};
  expect_fit((Int2){1280, 720}, (Fit){{}, size, {}, {1280, 720}});
  expect_fit((Int2){1280, 800}, (Fit){{}, size, {0, 40}, {1280, 720}});
  expect_fit((Int2){1000, 900}, (Fit){{}, size, {20, 180}, {960, 540}});
  expect_fit((Int2){300, 170}, (Fit){{10, 5}, {300, 170}, {}, {300, 170}});
}

static void test_a_window_position_becomes_a_canvas_position(void) {
  Picture_Layout const fixed = {{320, 180}, {320, 180}, 1};
  Picture_Layout const window = {{1000, 700}, {333, 233}, 3};
  struct {
    Vec2 point;
    f32 density;
    Int2 output;
    Picture_Layout layout;
    Vec2 canvas;
    bool inside;
  } const cases[] = {
      {{640, 360}, 1, {1280, 720}, fixed, {160, 90}, true},
      {{640, 360}, 2, {2560, 1440}, fixed, {160, 90}, true},
      {{427, 240}, 1.5f, {1281, 720}, fixed, {160.125f, 90}, true},
      {{0, 0}, 1, {1280, 800}, fixed, {0, -10}, false},
      {{0, 40}, 1, {1280, 800}, fixed, {0, 0}, true},
      {{0, 20}, 2, {2560, 1600}, fixed, {0, -5}, false},
      {{1279, 759}, 1, {1280, 800}, fixed, {319.75f, 179.75f}, true},
      {{1280, 760}, 1, {1280, 800}, fixed, {320, 180}, false},
      {{0, 0}, 1, {300, 170}, fixed, {10, 5}, true},
      {{500, 350}, 2, {1000, 700}, window, {1000.0f / 3, 700.0f / 3}, false},
      {{250, 175}, 2, {1000, 700}, window, {500.0f / 3, 350.0f / 3}, true},
  };
  for (usize index = 0; index < sizeof cases / sizeof cases[0]; index++) {
    Canvas_Point const result = window_to_canvas(cases[index].point, cases[index].density,
                                                 cases[index].output, cases[index].layout);
    GUARD(fabsf(result.position.x - cases[index].canvas.x) < 0.001f);
    GUARD(fabsf(result.position.y - cases[index].canvas.y) < 0.001f);
    GUARD(result.inside == cases[index].inside);
  }
}

static void test_frame_requests_are_kept_until_the_next_clear(void) {
  Frame *frame = calloc(1, sizeof *frame);
  GUARD(frame != nullptr);
  picture_sprite(&frame->picture, (Sprite){.size = {1, 1}});
  frame_sound(frame, sound_request(3, SOUND_EFFECTS));
  Sound_Request music = sound_request(2, SOUND_MUSIC);
  music.gain = 0.5f;
  frame_loop(frame, (Loop_Id){7}, music);
  GUARD(frame->picture.sprite_count == 1 && frame->sound_count == 1 && frame->loop_count == 1);
  Sound_Request const sound = frame->sounds[0];
  GUARD(sound.sound == 3 && sound.group == SOUND_EFFECTS);
  GUARD(sound.gain == 1 && sound.pan == 0 && sound.pitch == 1);
  Loop_Request const loop = frame->loops[0];
  GUARD(loop.id.value == 7 && loop.request.sound == 2 && loop.request.group == SOUND_MUSIC);
  GUARD(loop.request.gain == 0.5f && loop.request.pan == 0 && loop.request.pitch == 1);
  frame_clear(frame, (Picture_Layout){.scale = 1});
  GUARD(frame->picture.sprite_count == 0 && frame->sound_count == 0 && frame->loop_count == 0);
  free(frame);
}

static bool near(f32 value, f64 expected) {
  return fabs((f64)value - expected) <= 1e-6 * fmax(1, fabs(expected));
}

static void test_math_is_correct(void) {
  for (int step = -4000; step <= 4000; step++) {
    f32 const x = (f32)step * 0.037f;
    f64 const wide = (f64)x;
    GUARD(near(real_sin(x), sin(wide)));
    GUARD(near(real_cos(x), cos(wide)));
    GUARD(near(real_exp(x * 0.1f), exp((f64)(x * 0.1f))));
    if (fabs(cos(wide)) > 0.01) {
      GUARD(near(real_tan(x), tan(wide)));
    }
    if (step > 0) {
      GUARD(near(real_log(x), log(wide)));
      GUARD(near(real_pow(x, 1.3f), pow(wide, (f64)1.3f)));
    }
  }
}

static void test_math_gives_the_same_bits_on_each_system(void) {
  u64 hash = HASH_SEED;
  for (int step = 1; step <= 2000; step++) {
    f32 const x = (f32)step * 0.37f;
    f32 const values[] = {real_sin(x), real_cos(x),       real_tan(x),
                          real_log(x), real_pow(x, 1.3f), real_exp(x * 0.01f)};
    for (int index = 0; index < 6; index++) {
      hash = hash_float(hash, values[index]);
    }
  }
  if (hash != MATH_HASH) {
    (void)fprintf(stderr, "The hash is 0x%016" PRIx64 "\n", hash);
  }
  GUARD(hash == MATH_HASH);
}

typedef struct {
  u32 count;
} Save_First;

typedef struct {
  u32 best;
  u32 count;
} Save_Second;

typedef struct {
  u64 count;
  u32 best;
  u32 extra;
} Save_Third;

static void upgrade_first(void *data) {
  Save_First old;
  memcpy(&old, data, sizeof old);
  Save_Second const new = {.best = 100, .count = old.count};
  memcpy(data, &new, sizeof new);
}

static void upgrade_second(void *data) {
  Save_Second old;
  memcpy(&old, data, sizeof old);
  Save_Third const new = {.count = old.count, .best = old.best, .extra = 5};
  memcpy(data, &new, sizeof new);
}

static void test_a_save_goes_through_each_upgrade_after_its_version(void) {
  Save_Step const list[] = {{sizeof(Save_First), upgrade_first},
                            {sizeof(Save_Second), upgrade_second},
                            {sizeof(Save_Third), nullptr}};
  Save_Steps const steps = slice_of(Save_Steps, list);
  Save_First const first = {7};
  Save_Second const second = {30, 8};
  Save_Third const third = {9, 40, 1};
  Bytes const first_bytes = {.count = sizeof first, .data = (u8 const *)&first};
  Bytes const second_bytes = {.count = sizeof second, .data = (u8 const *)&second};
  Bytes const third_bytes = {.count = sizeof third, .data = (u8 const *)&third};
  Save_Third result = {};
  Save_Buffer const buffer = {sizeof result, &result};
  GUARD(save_upgrade(steps, 1, first_bytes, buffer));
  GUARD(result.count == 7 && result.best == 100 && result.extra == 5);
  GUARD(save_upgrade(steps, 2, second_bytes, buffer));
  GUARD(result.count == 8 && result.best == 30 && result.extra == 5);
  GUARD(save_upgrade(steps, 3, third_bytes, buffer));
  GUARD(result.count == 9 && result.best == 40 && result.extra == 1);
  GUARD(!save_upgrade(steps, 0, first_bytes, buffer));
  GUARD(!save_upgrade(steps, 4, third_bytes, buffer));
  GUARD(!save_upgrade(steps, 3, first_bytes, buffer));
  GUARD(result.count == 9 && result.best == 40 && result.extra == 1);
}

int main(void) {
  test_both_kinds_of_picture_have_room_for_the_smallest_canvas();
  test_the_picture_grows_in_whole_steps();
  test_a_window_position_becomes_a_canvas_position();
  test_frame_requests_are_kept_until_the_next_clear();
  test_math_is_correct();
  test_a_save_goes_through_each_upgrade_after_its_version();
  test_math_gives_the_same_bits_on_each_system();
  return 0;
}
