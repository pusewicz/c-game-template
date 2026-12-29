#include <SDL3/SDL.h>

#include "engine/storage/storage.h"
#include "game/save.h"

int LLVMFuzzerTestOneInput(u8 const *data, usize size);

int LLVMFuzzerTestOneInput(u8 const *data, usize size) {
  Bytes const file = {.count = size, .data = data};
  Stored const stored = storage_parse(file);
  GUARD(stored.status == STORAGE_LOADED || stored.data.count == 0);
  Save save = {};
  u32 const version = size > 0 ? data[0] : 0;
  (void)save_read(&save, version, file);
  return 0;
}
