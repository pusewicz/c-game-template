#include <SDL3/SDL.h>
#include <stdio.h>

#include "base/types.h"
#include "engine/cleanup.h"
#include "engine/storage/storage.h"
#include "module/module.h"

static constexpr int TICK_LIMIT = 300 * TICKS_PER_SECOND;

[[nodiscard]] static bool store_sample(API const *api, char const *directory, char const *path) {
  static alignas(ARENA_ALIGN) unsigned char memory[1024 * 1024];
  Arena arena = arena_make(memory, sizeof memory);
  FREE_LATER void *game = SDL_calloc(1, api->game.size);
  FREE_LATER u8 *data = SDL_calloc(1, api->save.size);
  GUARD(game != nullptr && data != nullptr);
  api->game_init(game, 7);
  for (int tick = 0; tick < TICK_LIMIT && api->game_status(game).save_revision == 0; tick++) {
    api->game_step(game, api->game_bot(game));
  }
  api->game_save(game, api->save.size, data);
  bool const stored = SDL_CreateDirectory(directory) &&
                      storage_store(&arena, path, api->save.version,
                                    (Bytes){.count = api->save.size, .data = data});
  arena_release(&arena);
  return stored;
}

int main(int argc, char *argv[]) {
  bool const check = argc == 3 && SDL_strcmp(argv[2], "-check") == 0;
  if (argc != 2 && !check) {
    (void)printf("Give the folder of the samples, and -check to only look for the newest one\n");
    return 1;
  }
  API const api = module_api(nullptr, (Profiler){});
  char path[PATH_SIZE];
  int const length = SDL_snprintf(path, sizeof path, "%s/%u-%016" SDL_PRIx64 ".save", argv[1],
                                  api.save.version, api.save.layout);
  GUARD(length > 0 && length < PATH_SIZE);
  bool const exists = SDL_GetPathInfo(path, nullptr);
  if (check) {
    if (!exists) {
      (void)printf("Save version %u has no sample. Run `rake save:sample`\n", api.save.version);
    }
    return exists ? 0 : 1;
  }
  if (exists) {
    (void)printf("%s exists already. A released sample must not change\n", path);
    return 0;
  }
  if (!store_sample(&api, argv[1], path)) {
    return 1;
  }
  (void)printf("%s\n", path);
  return 0;
}
