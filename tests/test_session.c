#include <inttypes.h>
#include <stdio.h>

#include "base/types.h"
#include "host/app.h"
#include "stand_in.h"
#include "test_files.h"

enum {
  STEPS = 900
};

static constexpr u64 STAND_IN_HASH = 0x01da329a7e4acd1e;
static constexpr Loaded_Save NO_SAVE = {};
static constexpr Window_Input NO_INPUT = {};
static Prompts const NO_PROMPTS = {};

typedef struct {
  char path[PATH_SIZE];
  u64 tick;
  u64 hash;
} Recorded;

typedef struct {
  Replay_End end;
  u64 tick;
  u64 hash;
  int checks;
} Played;

static App *game_create(u64 seed) {
  App *app = app_create();
  app->settings = settings_default();
  Api const api = stand_in_api();
  module_start(&app->module, &api, seed);
  GUARD(audio_init(&app->audio, nullptr));
  GUARD(app_load_assets(app));
  return app;
}

static void game_destroy(App *app) {
  session_close(&app->session, SESSION_END);
  replay_destroy(&app->replay);
  audio_destroy(&app->audio);
  module_destroy(&app->module);
  app_free(app);
}

static Loaded_Save old_save(App *app) {
  Module *m = &app->module;
  u64 const before = module_status(m).hash;
  for (int press = 0; press < 3; press++) {
    m->api.game_step(m->game, (Input){.pressed = action_bit(ACTION_PRIMARY)});
  }
  u8 *data = arena_push(&app->arena, m->api.save.size);
  GUARD(data != nullptr);
  m->api.game_save(m->game, m->api.save.size, data);
  Bytes const bytes = {.count = m->api.save.size, .data = data};
  m->api.game_init(m->game, m->seed);
  GUARD(m->api.game_load(m->game, m->api.save.version, bytes));
  GUARD(module_status(m).hash != before);
  return (Loaded_Save){.version = m->api.save.version, .bytes = bytes};
}

static Window_Input input_at(int step) {
  static Vec2 const directions[] = {{1, 0}, {0.3f, -0.7f}, {}, {-1, 0}, {0, 1}};
  Window_Input input = {.interrupted = step % 300 == 150};
  input.input.move = directions[(usize)(step / 40) % SDL_arraysize(directions)];
  if (step % 45 == 0) {
    input.input.held = action_bit(ACTION_PRIMARY);
    input.input.pressed = action_bit(ACTION_PRIMARY);
  }
  if (step % 300 == 170) {
    input.input.pressed |= action_bit(ACTION_MENU);
  }
  return input;
}

static void test_the_same_input_gives_the_same_hash_on_each_system(void) {
  App *app = game_create(7);
  Module *m = &app->module;
  for (int step = 0; step < STEPS; step++) {
    m->api.game_step(m->game, input_at(step).input);
  }
  u64 const hash = module_status(m).hash;
  if (hash != STAND_IN_HASH) {
    (void)fprintf(stderr, "The hash is 0x%016" PRIx64 "\n", hash);
  }
  GUARD(hash == STAND_IN_HASH);
  game_destroy(app);
}

static void open_session(App *app, char const *directory, Loaded_Save save, char path[PATH_SIZE]) {
  char name[SESSION_NAME_SIZE];
  GUARD(session_open(&app->session, directory, &app->module, save, name));
  path_join(path, directory, name);
}

static Recorded record_session(char const *directory, int steps) {
  Recorded recorded;
  App *app = game_create(7);
  open_session(app, directory, old_save(app), recorded.path);
  for (int step = 0; step < steps; step++) {
    app->options.bot = step % 200 < 100;
    Window_Input const input = input_at(step);
    app_update(app, &input, &NO_PROMPTS, TICK_SECONDS * (1 + step % 3) / 2);
  }
  Status const status = module_status(&app->module);
  recorded.tick = status.tick;
  recorded.hash = status.hash;
  game_destroy(app);
  return recorded;
}

static Played play_again(char const *path) {
  Replay replay = {};
  GUARD(replay_load(&replay, path));
  App *app = game_create(replay.header.seed);
  app->replay = replay;
  GUARD(replay_begin(&app->replay, &app->module));
  for (int step = 0; step < 4 * STEPS && app->replay.end == REPLAY_RUNNING; step++) {
    Window_Input const input = input_at(step / 7);
    app_update(app, &input, &NO_PROMPTS, TICK_SECONDS * (1 + step % 4));
  }
  Status const status = module_status(&app->module);
  Played const played = {app->replay.end, status.tick, status.hash, app->replay.checks};
  game_destroy(app);
  return played;
}

static void test_a_session_with_bot_input_and_pause_plays_again(void) {
  Test_Folder const folder = folder_create("session");
  Recorded const recorded = record_session(folder.path, STEPS);
  GUARD(recorded.tick > STEPS / 2);
  Played const played = play_again(recorded.path);
  GUARD(played.end == REPLAY_COMPLETE);
  GUARD(played.tick == recorded.tick);
  GUARD(played.hash == recorded.hash);
  GUARD((u64)played.checks == recorded.tick / SESSION_HASH_TICKS);
  folder_remove(&folder);
}

static void test_a_session_that_is_cut_off_plays_up_to_the_cut(void) {
  Test_Folder const folder = folder_create("session");
  Recorded const recorded = record_session(folder.path, STEPS);
  Bytes const bytes = load_bytes(recorded.path);
  char cut[PATH_SIZE];
  path_join(cut, folder.path, "cut.dat");
  GUARD(SDL_SaveFile(cut, bytes.data, bytes.count * 2 / 3 + 5));
  free_bytes(bytes);
  Played const played = play_again(cut);
  GUARD(played.end == REPLAY_CUT);
  GUARD(played.tick > 0 && played.tick < recorded.tick);
  GUARD(played.checks > 0);
  folder_remove(&folder);
}

static u32 change_an_input(char const *path) {
  Replay replay = {};
  GUARD(replay_load(&replay, path));
  usize size = 0;
  u8 *bytes = SDL_LoadFile(path, &size);
  GUARD(bytes != nullptr);
  usize const start = sizeof(Session_Header) + replay.header.save_size + sizeof(u32);
  u32 changed = 0;
  for (usize index = 0; index < replay.entry_count && changed == 0; index++) {
    Session_Entry entry = replay.entries[index];
    if (entry.kind == SESSION_INPUT && entry.tick > 200) {
      entry.move.x += 0.01f;
      SDL_memcpy(bytes + start + index * sizeof entry, &entry, sizeof entry);
      changed = entry.tick;
    }
  }
  GUARD(SDL_SaveFile(path, bytes, size));
  SDL_free(bytes);
  replay_destroy(&replay);
  return changed;
}

static void test_a_replay_reports_the_first_different_hash(void) {
  Test_Folder const folder = folder_create("session");
  Recorded const recorded = record_session(folder.path, STEPS);
  u32 const changed = change_an_input(recorded.path);
  GUARD(changed > 200);
  Played const played = play_again(recorded.path);
  GUARD(played.end == REPLAY_DIFFERENT);
  GUARD(played.tick == ((u64)changed / SESSION_HASH_TICKS + 1) * SESSION_HASH_TICKS);
  GUARD((u32)played.checks == changed / SESSION_HASH_TICKS);
  folder_remove(&folder);
}

static void test_a_reload_ends_the_replay_at_its_tick(void) {
  Test_Folder const folder = folder_create("session");
  App *app = game_create(7);
  char path[PATH_SIZE];
  open_session(app, folder.path, NO_SAVE, path);
  app->options.bot = true;
  for (int step = 0; step < 100; step++) {
    app_update(app, &NO_INPUT, &NO_PROMPTS, TICK_SECONDS);
  }
  session_close(&app->session, SESSION_RELOAD);
  app_update(app, &NO_INPUT, &NO_PROMPTS, TICK_SECONDS);
  game_destroy(app);
  Played const played = play_again(path);
  GUARD(played.end == REPLAY_RELOADED);
  GUARD(played.tick == 100);
  folder_remove(&folder);
}

static void test_another_version_commit_or_layout_gives_a_warning(void) {
  Test_Folder const folder = folder_create("session");
  Recorded const recorded = record_session(folder.path, 10);
  Module m = {};
  Api const api = stand_in_api();
  module_start(&m, &api, 1);
  Replay replay = {};
  GUARD(replay_load(&replay, recorded.path));
  Session_Header const good = replay.header;
  GUARD(replay_fits(&replay, &m));
  replay.header.version[0] += 1;
  GUARD(!replay_fits(&replay, &m));
  replay.header = good;
  replay.header.commit[0] += 1;
  GUARD(!replay_fits(&replay, &m));
  replay.header = good;
  replay.header.layout ^= 1;
  GUARD(!replay_fits(&replay, &m));
  replay_destroy(&replay);
  module_destroy(&m);
  folder_remove(&folder);
}

static void test_a_damaged_start_is_refused(void) {
  Test_Folder const folder = folder_create("session");
  Recorded const recorded = record_session(folder.path, 10);
  usize size = 0;
  u8 *bytes = SDL_LoadFile(recorded.path, &size);
  GUARD(bytes != nullptr);
  Replay replay = {};
  usize const sizes[] = {0, 10, sizeof(Session_Header), sizeof(Session_Header) + 5};
  for (usize index = 0; index < SDL_arraysize(sizes); index++) {
    GUARD(SDL_SaveFile(recorded.path, bytes, sizes[index]));
    GUARD(!replay_load(&replay, recorded.path));
  }
  bytes[offsetof(Session_Header, seed)] ^= 1;
  GUARD(SDL_SaveFile(recorded.path, bytes, size));
  GUARD(!replay_load(&replay, recorded.path));
  SDL_free(bytes);
  folder_remove(&folder);
}

static void test_the_replay_files_have_a_limit_in_number(void) {
  Test_Folder const folder = folder_create("session");
  App *app = game_create(7);
  char last[PATH_SIZE];
  for (int session = 0; session < SESSIONS_KEPT + 3; session++) {
    open_session(app, folder.path, NO_SAVE, last);
    session_close(&app->session, SESSION_END);
  }
  int count = 0;
  char **names = SDL_GlobDirectory(folder.path, nullptr, 0, &count);
  GUARD(names != nullptr && count == SESSIONS_KEPT);
  SDL_free(names);
  GUARD(file_exists(last));
  game_destroy(app);
  folder_remove(&folder);
}

static void test_a_replay_file_has_a_limit_in_size(void) {
  Test_Folder const folder = folder_create("session");
  App *app = game_create(7);
  char path[PATH_SIZE];
  open_session(app, folder.path, NO_SAVE, path);
  app->session.size = SESSION_SIZE_LIMIT - 5 * sizeof(Session_Entry);
  for (int step = 0; step < 10; step++) {
    session_input(&app->session, (Input){.move = {(f32)step, 0}});
  }
  GUARD(app->session.file == nullptr);
  Replay replay = {};
  GUARD(replay_load(&replay, path));
  GUARD(replay.entry_count == 5);
  GUARD(replay.entries[4].kind == SESSION_END);
  replay_destroy(&replay);
  game_destroy(app);
  folder_remove(&folder);
}

int main(void) {
  SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);
  test_the_same_input_gives_the_same_hash_on_each_system();
  test_a_session_with_bot_input_and_pause_plays_again();
  test_a_session_that_is_cut_off_plays_up_to_the_cut();
  test_a_replay_reports_the_first_different_hash();
  test_a_reload_ends_the_replay_at_its_tick();
  test_another_version_commit_or_layout_gives_a_warning();
  test_a_damaged_start_is_refused();
  test_the_replay_files_have_a_limit_in_number();
  test_a_replay_file_has_a_limit_in_size();
  return 0;
}
