#pragma once

#include "base/bytes.h"
#include "base/types.h"

enum {
  SAVE_VERSION = 1
};

// GAME: replace the count with what a player keeps between two runs.
typedef struct {
  u32 count;
} Save;

void save_write(Save const *save, usize size, void *data);
[[nodiscard]] bool save_read(Save *save, u32 version, Bytes data);
