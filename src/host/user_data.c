#include "host/user_data.h"

#include "base/types.h"
#include "engine/diagnostics/crash.h"
#include "game_info.h"
#include "host/settings.h"

static char const SETTINGS_NAME[] = "settings.txt";
static char const SAVE_NAME[] = "save.dat";

[[nodiscard]] static bool choose_directory(User_Data *data, char const *chosen) {
  if (chosen[0] == '\0') {
    char *path = SDL_GetPrefPath(nullptr, GAME_ID);
    if (path == nullptr) {
      return false;
    }
    usize const length = SDL_strlcpy(data->directory, path, sizeof data->directory);
    SDL_free(path);
    return length < sizeof data->directory;
  }
  return SDL_CreateDirectory(chosen) &&
         SDL_strlcpy(data->directory, chosen, sizeof data->directory) < sizeof data->directory;
}

bool user_data_open(User_Data *data, char const *chosen) {
  if (!choose_directory(data, chosen)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the folder for user data");
    data->directory[0] = '\0';
    return false;
  }
  usize length = SDL_strlen(data->directory);
  while (length > 1 &&
         (data->directory[length - 1] == '/' || data->directory[length - 1] == '\\')) {
    length -= 1;
    data->directory[length] = '\0';
  }
  return true;
}

void user_data_close(User_Data *data) {
  log_close(&data->log_file);
  *data = (User_Data){};
}

bool user_data_is_open(User_Data const *data) {
  return data->directory[0] != '\0';
}

void add_fact(char const *name, char const *value) {
  SDL_Log("%s: %s", name, value);
  crash_set_fact(name, value);
}

static char const *processor(void) {
#if defined(__aarch64__)
  return "arm64";
#elif defined(__wasm32__)
  return "wasm32";
#else
  return "x86_64";
#endif
}

void user_data_describe_program(void) {
  char system[64];
  SDL_snprintf(system, sizeof system, "%s %s", SDL_GetPlatform(), processor());
  add_fact("Game", GAME_NAME " " GAME_VERSION);
  add_fact("Commit", GAME_COMMIT);
  add_fact("System", system);
}

Settings user_data_load_settings(User_Data const *data, Arena *arena) {
  if (!user_data_is_open(data)) {
    return settings_default();
  }
  char path[PATH_SIZE];
  path_join(path, data->directory, SETTINGS_NAME);
  if (!file_exists(path)) {
    return settings_default();
  }
  Bytes text;
  if (!file_read(arena, path, &text)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot read the settings");
    return settings_default();
  }
  return settings_parse(text);
}

void user_data_store_settings(User_Data const *data, Settings const *settings) {
  if (!user_data_is_open(data)) {
    return;
  }
  char path[PATH_SIZE];
  char text[SETTINGS_TEXT_SIZE];
  path_join(path, data->directory, SETTINGS_NAME);
  settings_format(settings, text);
  Bytes const bytes = {.count = SDL_strlen(text), .data = (u8 const *)text};
  (void)file_replace(path, bytes, false);
}

Loaded_Save user_data_load_game(User_Data *data, Arena *arena, Module *m) {
  if (!user_data_is_open(data)) {
    return (Loaded_Save){};
  }
  char path[PATH_SIZE];
  path_join(path, data->directory, SAVE_NAME);
  Stored const stored = storage_load(arena, path, m->api.save.version);
  switch (stored.status) {
  case STORAGE_MISSING:
    break;
  case STORAGE_LOADED:
  case STORAGE_LOADED_BACKUP:
    if (m->api.game_load(m->game, stored.version, stored.data)) {
      return (Loaded_Save){.version = stored.version, .bytes = stored.data};
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The game cannot use its save of version %u. It stays as it is", stored.version);
    data->save_locked = true;
    break;
  case STORAGE_DAMAGED:
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The save and its backup are damaged. The game starts without them");
    break;
  case STORAGE_NEWER:
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The save has the newer version %u. The game does not save", stored.version);
    data->save_locked = true;
    break;
  }
  return (Loaded_Save){};
}

void user_data_store_game(User_Data const *data, Arena *arena, Module const *m) {
  if (!user_data_is_open(data) || data->save_locked) {
    return;
  }
  Save_Format const format = m->api.save;
  u8 *bytes = arena_push(arena, format.size);
  GUARD(bytes != nullptr);
  m->api.game_save(m->game, format.size, bytes);
  char path[PATH_SIZE];
  path_join(path, data->directory, SAVE_NAME);
  (void)storage_store(arena, path, format.version, (Bytes){.count = format.size, .data = bytes});
}
