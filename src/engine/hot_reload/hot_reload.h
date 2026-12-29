#pragma once

#include <SDL3/SDL.h>

typedef struct {
  SDL_SharedObject *handle;
  char *path;
} Loaded_Library;

typedef struct {
  char const *directory;
  char *source_path;
  SDL_Time last_write;
  int count;
  Loaded_Library *libraries;
} Loader;

[[nodiscard]] bool loader_init(Loader *loader, char const *name);
void loader_destroy(Loader *loader);
[[nodiscard]] SDL_SharedObject *loader_poll(Loader *loader);
