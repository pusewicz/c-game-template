#include "host/module.h"

#include "base/types.h"
#include "engine/diagnostics/crash.h"
#include "engine/profiler/profiler.h"
#include "layouts.h"
#include "module/module.h"

typedef u64 (*Layout_Function)(void);
typedef Api (*Api_Function)(Guard_Handler handler, Profiler profiler);

static void *block_allocate(Memory_Block block) {
  void *memory = SDL_aligned_alloc(block.align, block.size);
  GUARD(memory != nullptr);
  SDL_memset(memory, 0, block.size);
  return memory;
}

Status module_status(Module const *m) {
  return m->api.game_status(m->game);
}

void module_start(Module *m, Api const *api, u64 seed) {
  m->api = *api;
  m->seed = seed;
  m->game = block_allocate(api->game);
  m->view = block_allocate(api->view);
  api->game_init(m->game, seed);
  api->view_init(m->view, m->game);
}

[[nodiscard]] static bool library_api(SDL_SharedObject *library, Api *api) {
  Layout_Function const layout = (Layout_Function)SDL_LoadFunction(library, "module_layout");
  Api_Function const create = (Api_Function)SDL_LoadFunction(library, "module_api");
  if (layout == nullptr || create == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The library does not export the module API");
    return false;
  }
  if (layout() != LAYOUT_API) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The types in src/shared changed. Build and start the game again");
    return false;
  }
  *api = create(crash_guard, profiler_tracy());
  return true;
}

bool module_init(Module *m, char const *library_name, u64 seed) {
  Api api;
  m->reloads = library_name != nullptr;
  if (m->reloads) {
    if (!loader_init(&m->loader, library_name)) {
      return false;
    }
    SDL_SharedObject *library = loader_poll(&m->loader);
    if (library == nullptr) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot load the library of the game");
      return false;
    }
    if (!library_api(library, &api)) {
      return false;
    }
  } else {
    api = module_api(crash_guard, profiler_tracy());
  }
  module_start(m, &api, seed);
  return true;
}

void module_destroy(Module *m) {
  SDL_aligned_free(m->game);
  SDL_aligned_free(m->view);
  loader_destroy(&m->loader);
  *m = (Module){};
}

bool module_replace(Module *m, Api const *api) {
  PROFILE_ZONE("Replace module");
  Api const previous = m->api;
  u64 const tick = previous.game_status(m->game).tick;
  m->api = *api;
  bool const keep_game = api->game.layout == previous.game.layout;
  if (!keep_game) {
    SDL_aligned_free(m->game);
    m->game = block_allocate(api->game);
    api->game_init(m->game, m->seed);
  }
  bool const keep_view = api->view.layout == previous.view.layout;
  if (!keep_view) {
    SDL_aligned_free(m->view);
    m->view = block_allocate(api->view);
    api->view_init(m->view, m->game);
  }
  SDL_Log("Reloaded the library: game state %s (tick %" SDL_PRIu64 " -> %" SDL_PRIu64
          "), view state %s",
          keep_game ? "kept" : "reset", tick, module_status(m).tick, keep_view ? "kept" : "reset");
  return !keep_game;
}

Module_Change module_poll(Module *m) {
  Api api;
  SDL_SharedObject *library = m->reloads ? loader_poll(&m->loader) : nullptr;
  if (library == nullptr || !library_api(library, &api)) {
    return (Module_Change){};
  }
  bool const game_reset = module_replace(m, &api);
  return (Module_Change){.reloaded = true, .game_reset = game_reset};
}
