#pragma once

#include <SDL3/SDL.h>

#include "base/defer.h"

#define FREE_LATER DEFER(free_later)
#define CLOSE_LATER DEFER(close_later)

static inline void free_later(void *variable) {
  void *memory = nullptr;
  SDL_memcpy(&memory, variable, sizeof memory);
  SDL_free(memory);
}

static inline void close_later(SDL_IOStream **file) {
  if (*file != nullptr) {
    SDL_CloseIO(*file);
  }
}
