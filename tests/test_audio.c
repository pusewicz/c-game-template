#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>

#include "base/types.h"
#include "engine/audio/audio.h"

static constexpr f32 LEVEL = 0.25f;
static constexpr Sound_Request FULL = {.gain = 1, .pitch = 1};
static bool const NOTHING_PAUSED[SOUND_GROUP_COUNT] = {};
static bool const EFFECTS_PAUSED[SOUND_GROUP_COUNT] = {[SOUND_EFFECTS] = true};
static bool const MUSIC_PAUSED[SOUND_GROUP_COUNT] = {[SOUND_MUSIC] = true};

static atomic_int allocations;

static void add_clips(Audio *audio, usize frames, f32 level, int count) {
  Clip *clips = SDL_calloc((usize)count, sizeof *clips);
  GUARD(clips != nullptr);
  for (int index = 0; index < count; index++) {
    Stereo *samples = ma_malloc(frames * sizeof *samples, nullptr);
    GUARD(samples != nullptr);
    for (usize frame = 0; frame < frames; frame++) {
      samples[frame] = (Stereo){level, level};
    }
    clips[index] = (Clip){.count = frames, .frames = samples};
  }
  audio->clip_count = count;
  audio->clips = clips;
}

static Audio *fixture_create(usize frames, f32 level, int clip_count) {
  Audio *audio = SDL_calloc(1, sizeof *audio);
  GUARD(audio != nullptr);
  GUARD(audio_init(audio, nullptr));
  add_clips(audio, frames, level, clip_count);
  return audio;
}

static void fixture_destroy(Audio *audio) {
  audio_destroy(audio);
  SDL_free(audio);
}

static Stereo *output_create(usize count) {
  Stereo *output = SDL_calloc(count, sizeof *output);
  GUARD(output != nullptr);
  return output;
}

static void play(Audio *audio, Sound_Request request) {
  audio_update(audio, (Sound_Requests){.count = 1, .data = &request}, (Loop_Requests){});
}

static void loop(Audio *audio, Sound_Request request) {
  Loop_Request const requested = {.id = {3}, .request = request};
  audio_update(audio, (Sound_Requests){}, (Loop_Requests){.count = 1, .data = &requested});
}

static void update_nothing(Audio *audio) {
  audio_update(audio, (Sound_Requests){}, (Loop_Requests){});
}

static bool is_silent(int count, Stereo const frames[]) {
  for (int index = 0; index < count; index++) {
    if (frames[index].left != 0 || frames[index].right != 0) {
      return false;
    }
  }
  return true;
}

static bool near(f32 value, f32 expected) {
  return SDL_fabsf(value - expected) < 0.001f;
}

static void test_a_sound_plays_one_time_with_its_gain_and_pan(void) {
  Audio *audio = fixture_create(1000, LEVEL, 1);
  Sound_Request request = FULL;
  request.gain = 0.5f;
  request.pan = -1;
  play(audio, request);
  Stereo output[2000];
  audio_render(audio, 2000, output);
  GUARD(near(output[500].left, LEVEL / 2));
  GUARD(near(output[500].right, 0));
  GUARD(is_silent(900, output + 1100));
  update_nothing(audio);
  GUARD(!audio->voices[0].active);
  fixture_destroy(audio);
}

static void test_the_pitch_changes_the_length(void) {
  Audio *audio = fixture_create(1000, LEVEL, 1);
  Sound_Request request = FULL;
  request.pitch = 2;
  play(audio, request);
  Stereo output[1000];
  audio_render(audio, 1000, output);
  GUARD(near(output[450].left, LEVEL));
  GUARD(is_silent(400, output + 600));
  fixture_destroy(audio);
}

static void test_a_loop_plays_until_nobody_requests_it(void) {
  enum {
    COUNT = FADE_FRAMES * 4
  };
  Audio *audio = fixture_create(100, LEVEL, 1);
  Stereo *output = output_create(COUNT);
  loop(audio, FULL);
  audio_render(audio, COUNT, output);
  GUARD(output[0].left < LEVEL / 10);
  GUARD(near(output[COUNT - 1].left, LEVEL));
  loop(audio, FULL);
  GUARD(!audio->loops[1].active);
  update_nothing(audio);
  audio_render(audio, COUNT, output);
  GUARD(output[0].left > LEVEL * 0.9f);
  GUARD(is_silent(FADE_FRAMES * 2, &output[(usize)FADE_FRAMES * 2]));
  update_nothing(audio);
  GUARD(!audio->loops[0].active);
  SDL_free(output);
  fixture_destroy(audio);
}

static u64 cursor(Voice *voice) {
  ma_uint64 position = 0;
  GUARD(ma_sound_get_cursor_in_pcm_frames(&voice->sound, &position) == MA_SUCCESS);
  return position;
}

static void test_a_group_has_its_volume_and_pauses_alone(void) {
  enum {
    COUNT = SMOOTH_FRAMES * 4
  };
  Audio *audio = fixture_create(SAMPLE_RATE, LEVEL, 1);
  Stereo *output = output_create(COUNT);
  audio_set_volume(audio, (Audio_Volumes){.master = 0.5f, .groups = {1, 0.5f, 0}});
  Sound_Request request = FULL;
  request.group = SOUND_MUSIC;
  play(audio, request);
  request.group = SOUND_INTERFACE;
  play(audio, request);
  audio_render(audio, COUNT, output);
  GUARD(near(output[COUNT - 1].left, LEVEL / 4));

  play(audio, FULL);
  audio_set_paused(audio, EFFECTS_PAUSED);
  audio_render(audio, COUNT, output);
  GUARD(near(output[COUNT - 1].left, LEVEL / 4));
  u64 const before = cursor(&audio->voices[2]);
  audio_render(audio, COUNT, output);
  GUARD(cursor(&audio->voices[2]) == before);

  audio_set_paused(audio, NOTHING_PAUSED);
  audio_render(audio, COUNT, output);
  GUARD(near(output[COUNT - 1].left, LEVEL * 0.75f));
  SDL_free(output);
  fixture_destroy(audio);
}

static void test_many_loud_voices_stay_below_the_ceiling(void) {
  Audio *audio = fixture_create(2000, 1, 1);
  for (int count = 0; count < VOICE_COUNT * 2; count++) {
    play(audio, FULL);
  }
  Stereo output[1000];
  audio_render(audio, 1000, output);
  for (int index = 0; index < 1000; index++) {
    GUARD(SDL_fabsf(output[index].left) <= LIMITER_CEILING + 0.0001f);
  }
  fixture_destroy(audio);
}

static Stereo *play_script(void) {
  Audio *audio = fixture_create(5000, LEVEL, 3);
  Stereo *output = output_create((usize)SAMPLE_RATE);
  for (int block = 0; block < SAMPLE_RATE / 800; block++) {
    Sound_Request request = FULL;
    request.sound = block % 3;
    request.pan = (f32)(block % 5) / 2 - 1;
    request.pitch = 1 + (f32)(block % 7) / 10;
    if (block % 2 == 0) {
      play(audio, request);
    } else {
      loop(audio, request);
    }
    audio_render(audio, 800, output + (isize)block * 800);
  }
  fixture_destroy(audio);
  return output;
}

static void test_two_runs_give_the_same_bytes(void) {
  Stereo *first = play_script();
  Stereo *second = play_script();
  GUARD(!is_silent(SAMPLE_RATE, first));
  GUARD(SDL_memcmp(first, second, (usize)SAMPLE_RATE * sizeof *first) == 0);
  SDL_free(first);
  SDL_free(second);
}

static void test_a_used_voice_leaves_nothing(void) {
  Audio *fresh = fixture_create(900, 0.1f, 1);
  Audio *used = fixture_create(900, 0.1f, 1);
  Stereo first[1000];
  Stereo second[1000];
  Sound_Request loud = FULL;
  loud.gain = 4;
  loud.pan = 1;
  loud.pitch = 1.7f;
  for (int count = 0; count < 1000; count++) {
    play(used, loud);
    audio_render(used, 37, first);
  }
  for (int index = 0; index < VOICE_COUNT; index++) {
    if (used->voices[index].active) {
      GUARD(ma_sound_stop(&used->voices[index].sound) == MA_SUCCESS);
    }
  }
  used->limiter_gain = 1;
  play(used, FULL);
  play(fresh, FULL);
  audio_render(used, 1000, first);
  audio_render(fresh, 1000, second);
  GUARD(SDL_memcmp(first, second, sizeof first) == 0);
  fixture_destroy(fresh);
  fixture_destroy(used);
}

static void *count_malloc(usize size, void *user_data) {
  (void)user_data;
  atomic_fetch_add(&allocations, 1);
  return malloc(size);
}

static void *count_realloc(void *memory, usize size, void *user_data) {
  (void)user_data;
  atomic_fetch_add(&allocations, 1);
  return realloc(memory, size);
}

static void count_free(void *memory, void *user_data) {
  (void)user_data;
  free(memory);
}

static void test_rendering_does_not_allocate(void) {
  ma_allocation_callbacks const callbacks = {
      .onMalloc = count_malloc, .onRealloc = count_realloc, .onFree = count_free};
  Audio *audio = SDL_calloc(1, sizeof *audio);
  GUARD(audio != nullptr);
  GUARD(audio_init(audio, &callbacks));
  add_clips(audio, 3000, LEVEL, 1);
  GUARD(atomic_load(&allocations) > 0);
  Stereo output[800];
  for (int step = 0; step < 200; step++) {
    Sound_Request request = FULL;
    request.pitch = 1 + (f32)(step % 9) / 10;
    play(audio, request);
    loop(audio, request);
    audio_set_paused(audio, step % 11 == 0 ? MUSIC_PAUSED : NOTHING_PAUSED);
    int const before = atomic_load(&allocations);
    audio_render(audio, 800, output);
    GUARD(atomic_load(&allocations) == before);
  }
  fixture_destroy(audio);
}

static void test_the_decoder_makes_stereo_samples(void) {
  static u8 const wave[] = {
      'R',  'I', 'F', 'F', 0x28, 0,   0,   0,   'W',  'A',  'V', 'E', 'f', 'm',  't', ' ',
      0x10, 0,   0,   0,   1,    0,   1,   0,   0x80, 0xbb, 0,   0,   0,   0x77, 1,   0,
      2,    0,   16,  0,   'd',  'a', 't', 'a', 4,    0,    0,   0,   0,   0x40, 0,   0xc0,
  };
  Clip clip;
  GUARD(audio_decode((Bytes){.count = sizeof wave, .data = wave}, &clip));
  GUARD(clip.count == 2);
  GUARD(clip.frames[0].left == 0.5f && clip.frames[0].right == 0.5f);
  GUARD(clip.frames[1].left == -0.5f && clip.frames[1].right == -0.5f);
  ma_free(clip.frames, nullptr);
}

static void test_the_decoder_reads_ogg(void) {
  static u8 const FILE[] = {
#embed "fixtures/tone.ogg"
  };
  Clip clip = {};
  GUARD(audio_decode((Bytes){.count = sizeof FILE, .data = FILE}, &clip));
  GUARD(clip.count == 4800);
  f32 peak = 0;
  for (usize frame = 0; frame < clip.count; frame++) {
    peak = SDL_max(peak, clip.frames[frame].left);
  }
  GUARD(SDL_fabsf(peak - 0.5f) < 0.1f);
  ma_free(clip.frames, nullptr);
}

#ifndef __EMSCRIPTEN__
static void test_the_game_and_the_sound_thread_run_together(void) {
  GUARD(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
  Audio *audio = fixture_create(500, LEVEL, 1);
  GUARD(audio_open_output(audio));
  for (int step = 0; step < 20'000; step++) {
    Sound_Request request = FULL;
    request.pitch = 1 + (f32)(step % 13) / 10;
    play(audio, request);
    if (step % 3 == 0) {
      loop(audio, request);
    }
    audio_set_paused(audio, step % 50 < 5 ? MUSIC_PAUSED : NOTHING_PAUSED);
    audio_set_output_active(audio, step % 200 != 0);
  }
  for (int wait = 0; wait < 500 && ma_engine_get_time_in_pcm_frames(&audio->engine) == 0; wait++) {
    SDL_Delay(10);
  }
  GUARD(ma_engine_get_time_in_pcm_frames(&audio->engine) > 0);
  fixture_destroy(audio);
}
#endif

static void test_the_system_gives_the_exact_pi(void) {
  GUARD(M_PI == 3.14159265358979323846);
}

int main(void) {
  test_the_system_gives_the_exact_pi();
  test_a_sound_plays_one_time_with_its_gain_and_pan();
  test_the_pitch_changes_the_length();
  test_a_loop_plays_until_nobody_requests_it();
  test_a_group_has_its_volume_and_pauses_alone();
  test_many_loud_voices_stay_below_the_ceiling();
  test_two_runs_give_the_same_bytes();
  test_a_used_voice_leaves_nothing();
  test_rendering_does_not_allocate();
  test_the_decoder_makes_stereo_samples();
  test_the_decoder_reads_ogg();
#ifndef __EMSCRIPTEN__
  test_the_game_and_the_sound_thread_run_together();
#endif
  return 0;
}
