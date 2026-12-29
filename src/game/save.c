#include "game/save.h"

#include "base/types.h"
#include "shared/save.h"

enum {
  SAVE_WORDS = 32
};

static_assert(sizeof(Save) <= SAVE_WORDS * sizeof(u64));

static Save_Step const SAVE_STEPS[] = {{.size = sizeof(Save)}};

static_assert(ARRAY_COUNT(SAVE_STEPS) == SAVE_VERSION);

void save_write(Save const *save, usize size, void *data) {
  GUARD(size == sizeof *save);
  __builtin_memcpy(data, save, sizeof *save);
}

bool save_read(Save *save, u32 version, Bytes data) {
  u64 words[SAVE_WORDS];
  Save_Buffer const buffer = {.size = sizeof words, .data = words};
  if (!save_upgrade(slice_of(Save_Steps, SAVE_STEPS), version, data, buffer)) {
    return false;
  }
  __builtin_memcpy(save, words, sizeof *save);
  return true;
}
