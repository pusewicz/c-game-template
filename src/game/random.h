#pragma once

#include "base/types.h"

typedef struct {
  u64 state;
} Random;

u64 random_next(Random *random);
[[nodiscard]] int random_index(Random *random, int count);
