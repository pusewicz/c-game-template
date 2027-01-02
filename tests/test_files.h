#pragma once

#include <SDL3/SDL.h>
#include <unistd.h>

#include "base/types.h"
#include "engine/storage/storage.h"

typedef struct {
  char path[PATH_SIZE];
} Test_Folder;

static inline Test_Folder folder_create(char const *name) {
  Test_Folder folder;
  int const length =
      SDL_snprintf(folder.path, sizeof folder.path, "build/test_data/%s-%" SDL_PRIu64 "-%d", name,
                   SDL_GetPerformanceCounter(), SDL_rand(1000000));
  GUARD(length > 0 && length < PATH_SIZE);
  GUARD(SDL_CreateDirectory(folder.path));
  return folder;
}

static inline void folder_remove(Test_Folder const *folder) {
  int count = 0;
  char **names = SDL_GlobDirectory(folder->path, nullptr, 0, &count);
  GUARD(names != nullptr);
  for (int index = 0; index < count; index++) {
    char path[PATH_SIZE];
    path_join(path, folder->path, names[index]);
    GUARD(SDL_RemovePath(path));
  }
  SDL_free(names);
  GUARD(rmdir(folder->path) == 0);
}

static inline Bytes load_bytes(char const *path) {
  usize size = 0;
  void *data = SDL_LoadFile(path, &size);
  GUARD(data != nullptr);
  return (Bytes){.count = size, .data = data};
}

static inline void free_bytes(Bytes bytes) {
  SDL_free((void *)(uptr)bytes.data);
}
