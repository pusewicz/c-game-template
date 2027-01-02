#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/hash.h"
#include "base/real.h"
#include "base/types.h"
#include "shared/frame.h"
#include "shared/save.h"

static constexpr u64 MATH_HASH = 0x258ba9b159bdb2a8;

static void test_frame_requests_are_kept_until_the_next_clear(void) {
  Frame *frame = calloc(1, sizeof *frame);
  GUARD(frame != nullptr);
  frame_sound(frame, sound_request(3, SOUND_EFFECTS));
  Sound_Request music = sound_request(2, SOUND_MUSIC);
  music.gain = 0.5f;
  frame_loop(frame, (Loop_Id){7}, music);
  GUARD(frame->sound_count == 1 && frame->loop_count == 1);
  Sound_Request const sound = frame->sounds[0];
  GUARD(sound.sound == 3 && sound.group == SOUND_EFFECTS);
  GUARD(sound.gain == 1 && sound.pan == 0 && sound.pitch == 1);
  Loop_Request const loop = frame->loops[0];
  GUARD(loop.id.value == 7 && loop.request.sound == 2 && loop.request.group == SOUND_MUSIC);
  GUARD(loop.request.gain == 0.5f && loop.request.pan == 0 && loop.request.pitch == 1);
  frame_clear(frame);
  GUARD(frame->sound_count == 0 && frame->loop_count == 0);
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

static void test_the_arc_cosine_is_correct(void) {
  for (int step = -1000; step <= 1000; step++) {
    f32 const x = (f32)step / 1000;
    GUARD(near(real_acos(x), acos((f64)x)));
  }
  GUARD(isnan(real_acos(1.001f)) && isnan(real_acos(-1.001f)) && isnan(real_acos(NAN)));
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
  test_frame_requests_are_kept_until_the_next_clear();
  test_math_is_correct();
  test_the_arc_cosine_is_correct();
  test_a_save_goes_through_each_upgrade_after_its_version();
  test_math_gives_the_same_bits_on_each_system();
  return 0;
}
