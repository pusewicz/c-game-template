#include <string.h>

#include "base/arena.h"
#include "base/types.h"

int LLVMFuzzerTestOneInput(u8 const *data, usize size);

// Each byte is an operation: 0 resets, anything else allocates that many bytes.
int LLVMFuzzerTestOneInput(u8 const *data, usize size) {
  static alignas(ARENA_ALIGN) unsigned char memory[1024];
  Arena arena = arena_make(memory, sizeof memory);
  for (usize i = 0; i < size; i++) {
    if (data[i] == 0) {
      arena_reset(&arena);
      continue;
    }
    void *block = arena_push(&arena, data[i]);
    if (block != nullptr) {
      memset(block, 0xAB, data[i]);
    }
    GUARD(arena.used <= arena.capacity);
  }
  arena_release(&arena);
  return 0;
}
