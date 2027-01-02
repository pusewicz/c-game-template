#include "engine/hot_reload/hot_reload.h"

#include "base/guard.h"
#include "base/types.h"
#include "engine/cleanup.h"

#ifdef _WIN32
#define LIBRARY_EXTENSION "dll"
#elifdef __APPLE__
#define LIBRARY_EXTENSION "dylib"
#else
#define LIBRARY_EXTENSION "so"
#endif

#ifdef PROFILE
static constexpr bool KEEP_LIBRARIES = true;
#else
static constexpr bool KEEP_LIBRARIES = false;
#endif

bool loader_init(Loader *loader, char const *name) {
  *loader = (Loader){.directory = SDL_GetBasePath()};
  if (loader->directory == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot find the executable directory: %s",
                 SDL_GetError());
    return false;
  }
  return SDL_asprintf(&loader->source_path, "%s%s." LIBRARY_EXTENSION, loader->directory, name) > 0;
}

void loader_destroy(Loader *loader) {
  for (int index = 0; index < loader->count; index++) {
    if (!KEEP_LIBRARIES) {
      SDL_UnloadObject(loader->libraries[index].handle);
    }
    SDL_RemovePath(loader->libraries[index].path);
    SDL_free(loader->libraries[index].path);
  }
  SDL_free(loader->libraries);
  SDL_free(loader->source_path);
  *loader = (Loader){};
}

[[nodiscard]] static bool keep_library(Loader *loader, Loaded_Library library) {
  usize const size = ((usize)loader->count + 1) * sizeof library;
  Loaded_Library *libraries = SDL_realloc(loader->libraries, size);
  if (libraries == nullptr) {
    return false;
  }
  loader->libraries = libraries;
  loader->libraries[loader->count] = library;
  loader->count += 1;
  return true;
}

SDL_SharedObject *loader_poll(Loader *loader) {
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(loader->source_path, &info) || info.modify_time == loader->last_write) {
    return nullptr;
  }
  loader->last_write = info.modify_time;

  FREE_LATER char *path = nullptr;
  int const length = SDL_asprintf(&path, "%shot_%" SDL_PRIu64 "_%d." LIBRARY_EXTENSION,
                                  loader->directory, SDL_GetPerformanceCounter(), loader->count);
  GUARD(length > 0);
  if (!SDL_CopyFile(loader->source_path, path)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot copy the library: %s", SDL_GetError());
    return nullptr;
  }
  SDL_SharedObject *handle = SDL_LoadObject(path);
  if (handle == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot load the library: %s", SDL_GetError());
  } else if (keep_library(loader, (Loaded_Library){handle, path})) {
    path = nullptr;
    return handle;
  }
  SDL_RemovePath(path);
  return nullptr;
}
