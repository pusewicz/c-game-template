#include <stdio.h>

#include "base/types.h"
#include "host/clock.h"
#include "host/module.h"
#include "host/options.h"
#include "host/settings.h"
#include "host/user_data.h"
#include "layouts.h"
#include "stand_in.h"
#include "test_files.h"

enum {
  FAULT_SIZE = 256
};

static constexpr int BOT_LIMIT_TICKS = 300 * TICKS_PER_SECOND;
static char const SAVE_SAMPLES[] = "src/game/saves";
static alignas(ARENA_ALIGN) unsigned char memory[1024 * 1024];

static void test_the_clock_makes_whole_ticks_and_keeps_the_rest(void) {
  Clock clock = {};
  GUARD(clock_advance(&clock, 0.5 / 60, 0) == 0);
  GUARD(SDL_fabsf(clock_tick_fraction(&clock) - 0.5f) < 0.001f);
  GUARD(clock_advance(&clock, 1.5 / 60, 0) == 2);
  GUARD(clock_advance(&clock, 10, 0) == 6);
}

static void test_a_press_waits_for_the_next_tick(void) {
  Clock clock = {};
  GUARD(clock_advance(&clock, 0.1 / 60, action_bit(ACTION_PRIMARY)) == 0);
  GUARD(clock_advance(&clock, 1.0 / 60, 0) == 1);
  GUARD(clock_take_pressed(&clock) == action_bit(ACTION_PRIMARY));
  GUARD(clock_take_pressed(&clock) == 0);
}

static void test_a_long_gap_of_the_wall_clock_is_a_sleep(void) {
  Clock clock = {};
  SDL_Time const start = 1'000'000 * SDL_NS_PER_SECOND;
  SDL_Time const hour = 3600 * SDL_NS_PER_SECOND;
  GUARD(!clock_slept(&clock, start));
  GUARD(!clock_slept(&clock, start + SDL_NS_PER_SECOND));
  GUARD(clock_slept(&clock, start + hour));
  GUARD(!clock_slept(&clock, start + hour + SDL_NS_PER_SECOND));
}

static void fake_game_init(void *game, u64 seed) {
  *(u64 *)game = seed;
}

static Status fake_game_status(void const *game) {
  return (Status){.tick = *(u64 const *)game};
}

static void fake_view_init(void *view, void const *game) {
  (void)game;
  *(u64 *)view = 100;
}

static Api fake_api(u64 game_layout, u64 view_layout) {
  return (Api){
      .game = {sizeof(u64), alignof(u64), game_layout},
      .view = {sizeof(u64), alignof(u64), view_layout},
      .game_init = fake_game_init,
      .game_status = fake_game_status,
      .view_init = fake_view_init,
  };
}

static void expect_after_replace(Api replacement, u64 game, u64 view) {
  Module m = {};
  Api const first = fake_api(1, 1);
  module_start(&m, &first, 5);
  *(u64 *)m.game = 77;
  *(u64 *)m.view = 88;
  (void)module_replace(&m, &replacement);
  GUARD(*(u64 *)m.game == game);
  GUARD(*(u64 *)m.view == view);
  module_destroy(&m);
}

static void test_a_reload_resets_only_the_state_with_a_new_layout(void) {
  expect_after_replace(fake_api(1, 1), 77, 88);
  expect_after_replace(fake_api(1, 2), 77, 100);
  expect_after_replace(fake_api(2, 1), 5, 88);
}

static Settings parse_text(char const *text) {
  return settings_parse((Bytes){.count = SDL_strlen(text), .data = (u8 const *)text});
}

static void test_settings_come_back_from_their_text(void) {
  Settings settings = settings_default();
  settings.volumes[VOLUME_MUSIC] = 3;
  settings.full_screen = true;
  settings.keys[ACTION_PRIMARY] = 44;
  settings.keys[ACTION_LEFT] = 10;
  settings.buttons[ACTION_MENU] = 5;
  char text[SETTINGS_TEXT_SIZE];
  settings_format(&settings, text);
  Settings const parsed = parse_text(text);
  GUARD(settings_equal(&parsed, &settings));
}

static void test_wrong_settings_get_the_default(void) {
  Settings const settings = parse_text("\nvolume.Music = 99\nvolume.Effects = many\n"
                                       "language = German\nfull_screen = true\r\n"
                                       "key.Up = 100000\ncolor = red\nno value");
  Settings expected = settings_default();
  expected.full_screen = true;
  GUARD(settings_equal(&settings, &expected));
  Settings const conflict = parse_text("key.Up = 44\nkey.Down = 44\nvolume.Master = 1");
  GUARD(conflict.keys[ACTION_UP] == 0 && conflict.keys[ACTION_DOWN] == 0);
  GUARD(conflict.volumes[VOLUME_MASTER] == 1);
}

static void test_each_setting_is_in_the_file(void) {
  static char const *const fields[] = {FIELDS_SETTINGS};
  Settings const settings = settings_default();
  char text[SETTINGS_TEXT_SIZE + 1] = "\n";
  settings_format(&settings, text + 1);
  for (usize index = 0; index < SDL_arraysize(fields); index++) {
    char line[64];
    SDL_snprintf(line, sizeof line, "\n%s", fields[index]);
    usize const length = SDL_strlen(line);
    if (line[length - 1] == 's') {
      line[length - 1] = '\0';
    }
    if (SDL_strstr(text, line) == nullptr) {
      (void)fprintf(stderr, "Add %s in src/host/settings.c\n", fields[index]);
    }
    GUARD(SDL_strstr(text, line) != nullptr);
  }
}

static Bytes saved_bytes(Arena *arena, Module const *m) {
  u8 *bytes = arena_push(arena, m->api.save.size);
  GUARD(bytes != nullptr);
  m->api.game_save(m->game, m->api.save.size, bytes);
  return (Bytes){.count = m->api.save.size, .data = bytes};
}

static bool bytes_equal(Bytes a, Bytes b) {
  return a.count == b.count && SDL_memcmp(a.data, b.data, a.count) == 0;
}

static void test_the_save_survives_a_restart(void) {
  Test_Folder const folder = folder_create("host");
  Arena arena = arena_make(memory, sizeof memory);
  User_Data data = {};
  GUARD(user_data_open(&data, folder.path));
  GUARD(SDL_strcmp(data.directory, folder.path) == 0);
  Module first = {};
  Api const api = stand_in_api();
  module_start(&first, &api, 7);
  for (int tick = 0; tick < BOT_LIMIT_TICKS && !module_status(&first).bot_finished; tick++) {
    first.api.game_step(first.game, first.api.game_bot(first.game));
  }
  user_data_store_game(&data, &arena, &first);
  Module second = {};
  module_start(&second, &api, 8);
  Bytes const fresh = saved_bytes(&arena, &second);
  user_data_load_game(&data, &arena, &second);
  Bytes const loaded = saved_bytes(&arena, &second);
  GUARD(bytes_equal(loaded, saved_bytes(&arena, &first)));
  GUARD(!bytes_equal(loaded, fresh));
  module_destroy(&first);
  module_destroy(&second);
  user_data_close(&data);
  arena_release(&arena);
  folder_remove(&folder);
}

static bool sample_loads(Arena *arena, Module const *m, char const *path, u32 version) {
  Stored const stored = storage_load(arena, path, m->api.save.version);
  return stored.status == STORAGE_LOADED && stored.version == version &&
         m->api.game_load(m->game, version, stored.data);
}

static bool version_is_correct(Arena *arena, Module const *m, char const *directory, u32 version,
                               char fault[FAULT_SIZE]) {
  Save_Format const format = m->api.save;
  bool const newest = version == format.version;
  char newest_name[64];
  SDL_snprintf(newest_name, sizeof newest_name, "%u-%016" SDL_PRIx64 ".save", format.version,
               format.layout);
  char pattern[32];
  SDL_snprintf(pattern, sizeof pattern, "%u-*", version);
  int count = 0;
  char **names = SDL_GlobDirectory(directory, pattern, 0, &count);
  for (int index = 0; index < count && fault[0] == '\0'; index++) {
    char path[PATH_SIZE];
    path_join(path, directory, names[index]);
    if (newest && SDL_strcmp(names[index], newest_name) != 0) {
      SDL_snprintf(fault, FAULT_SIZE,
                   "The type Save changed after its sample %s. Increase SAVE_VERSION and add an "
                   "upgrade step",
                   names[index]);
    } else if (!sample_loads(arena, m, path, version)) {
      SDL_snprintf(fault, FAULT_SIZE, "The sample %s does not load", names[index]);
    }
  }
  SDL_free(names);
  if (fault[0] == '\0' && (count > 1 || (count == 0 && !newest))) {
    SDL_snprintf(fault, FAULT_SIZE,
                 "Save version %u has %d samples, not 1. Make it with `rake save:sample` in a "
                 "commit that has this version",
                 version, count);
  }
  return fault[0] == '\0';
}

static void find_sample_fault(Module const *m, char const *directory, char fault[FAULT_SIZE]) {
  Arena arena = arena_make(memory, sizeof memory);
  fault[0] = '\0';
  for (u32 version = 1; version <= m->api.save.version; version++) {
    if (!version_is_correct(&arena, m, directory, version, fault)) {
      break;
    }
  }
  arena_release(&arena);
}

static void test_each_released_save_still_loads(void) {
  Module m = {};
  GUARD(module_init(&m, nullptr, 1));
  char fault[FAULT_SIZE];
  find_sample_fault(&m, SAVE_SAMPLES, fault);
  if (fault[0] != '\0') {
    (void)fprintf(stderr, "%s\n", fault);
  }
  GUARD(fault[0] == '\0');
  module_destroy(&m);
}

static bool fake_game_load(void *game, u32 version, Bytes data) {
  (void)game;
  return data.count == version;
}

static void store_sample(char const *directory, char const *name, u32 version, usize size) {
  static u8 const bytes[4] = {1, 2, 3, 4};
  Arena arena = arena_make(memory, sizeof memory);
  char path[PATH_SIZE];
  path_join(path, directory, name);
  GUARD(storage_store(&arena, path, version, (Bytes){.count = size, .data = bytes}));
  arena_release(&arena);
}

static void remove_sample(char const *directory, char const *name) {
  char path[PATH_SIZE];
  path_join(path, directory, name);
  GUARD(SDL_RemovePath(path));
}

static void expect_sample_fault(Module const *m, char const *directory, char const *part) {
  char fault[FAULT_SIZE];
  find_sample_fault(m, directory, fault);
  GUARD(part[0] == '\0' ? fault[0] == '\0' : SDL_strstr(fault, part) != nullptr);
}

static void test_the_check_of_the_save_samples_finds_each_fault(void) {
  Test_Folder const folder = folder_create("saves");
  char const *directory = folder.path;
  Module m = {
      .api = {.save = {.version = 2, .size = 2, .layout = 0xab}, .game_load = fake_game_load}};
  expect_sample_fault(&m, directory, "Save version 1 has 0 samples");
  store_sample(directory, "1-01.save", 1, 1);
  expect_sample_fault(&m, directory, "");
  store_sample(directory, "2-00000000000000ab.save", 2, 2);
  expect_sample_fault(&m, directory, "");
  m.api.save.layout = 0xcd;
  expect_sample_fault(&m, directory, "The type Save changed after its sample");
  m.api.save.layout = 0xab;
  store_sample(directory, "1-02.save", 1, 1);
  expect_sample_fault(&m, directory, "Save version 1 has 2 samples");
  remove_sample(directory, "1-02.save");
  remove_sample(directory, "2-00000000000000ab.save");
  remove_sample(directory, "1-01.save");
  store_sample(directory, "1-01.save", 1, 3);
  expect_sample_fault(&m, directory, "does not load");
  folder_remove(&folder);
}

static Options_Result parse_option(Options *options, char *argument) {
  char name[] = "game";
  char *arguments[] = {name, argument, nullptr};
  *options = options_default();
  return options_parse(options, 2, arguments);
}

static void test_options_are_read_and_wrong_ones_are_refused(void) {
  Options options;
  GUARD(parse_option(&options, (char[]){"-seed:18446744073709551615"}) == OPTIONS_START);
  GUARD(options.seed == UINT64_MAX);
  GUARD(parse_option(&options, (char[]){"-seconds:2.5"}) == OPTIONS_START);
  GUARD(options.seconds == 2.5);
  GUARD(parse_option(&options, (char[]){"-data:C:\\folder"}) == OPTIONS_START);
  GUARD(SDL_strcmp(options.data, "C:\\folder") == 0);
  GUARD(parse_option(&options, (char[]){"-crash:Stack"}) == OPTIONS_START);
  GUARD(options.crash == CRASH_STACK);
  GUARD(parse_option(&options, (char[]){"-bot"}) == OPTIONS_START);
  GUARD(options.bot);
  GUARD(parse_option(&options, (char[]){"-help"}) == OPTIONS_HELP);
  char *const wrong[] = {
      (char[]){"seed"},         (char[]){"-seed"},
      (char[]){"-seed:"},       (char[]){"-seed:-1"},
      (char[]){"-seed:1x"},     (char[]){"-bot:1"},
      (char[]){"-crash:Fun"},   (char[]){"-frames:9999999999"},
      (char[]){"-seconds:nan"}, (char[]){"-seconds:-1"},
      (char[]){"-unknown"},
  };
  for (usize index = 0; index < SDL_arraysize(wrong); index++) {
    GUARD(parse_option(&options, wrong[index]) == OPTIONS_WRONG);
  }
}

int main(void) {
  test_the_clock_makes_whole_ticks_and_keeps_the_rest();
  test_a_press_waits_for_the_next_tick();
  test_a_long_gap_of_the_wall_clock_is_a_sleep();
  test_a_reload_resets_only_the_state_with_a_new_layout();
  test_settings_come_back_from_their_text();
  test_each_setting_is_in_the_file();
  test_the_save_survives_a_restart();
  test_each_released_save_still_loads();
  test_the_check_of_the_save_samples_finds_each_fault();
  SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);
  test_wrong_settings_get_the_default();
  test_options_are_read_and_wrong_ones_are_refused();
  return 0;
}
