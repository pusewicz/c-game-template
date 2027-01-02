#pragma once

#include <SDL3/SDL.h>

#include "base/types.h"

enum {
  LOG_SIZE_LIMIT = 1024 * 1024,
  LOG_KEPT_FILES = 3
};

typedef struct {
  SDL_IOStream *file;
  usize size;
} LogFile;

[[nodiscard]] bool log_open(LogFile *log, char const *directory);
void log_close(LogFile *log);
void log_to_console(void);
