#pragma once

#include "base/guard.h"
#include "base/types.h"

// Bump allocator over caller-owned memory. Under ASan, overflows between
// allocations and use after reset are reported.
typedef struct {
  usize capacity;
  usize used;
  unsigned char *memory COUNTED_BY(capacity);
} Arena;

enum {
  ARENA_ALIGN = 16
};

// memory must be aligned to ARENA_ALIGN.
[[nodiscard]] Arena arena_make(void *memory, usize capacity);

// Returns uninitialised memory aligned to ARENA_ALIGN, or nullptr when full.
[[nodiscard]] void *arena_push(Arena *arena, usize size);

void arena_reset(Arena *arena);

// Call before freeing or reusing the backing memory.
void arena_release(Arena *arena);
