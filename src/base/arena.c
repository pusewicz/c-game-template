#include "base/arena.h"

#include "base/types.h"

Arena arena_make(void *memory, usize capacity) {
  GUARD(memory != nullptr);
  GUARD((uptr)memory % ARENA_ALIGN == 0);
  POISON(memory, capacity);
  return (Arena){.capacity = capacity, .used = 0, .memory = memory};
}

void *arena_push(Arena *arena, usize size) {
  usize const available = arena->capacity - arena->used;
  if (size > available) {
    return nullptr;
  }
  usize const padding = (ARENA_ALIGN - size % ARENA_ALIGN) % ARENA_ALIGN;
  if (padding + REDZONE > available - size) {
    return nullptr;
  }
  void *result = arena->memory + arena->used;
  UNPOISON(result, size);
  arena->used += size + padding + REDZONE;
  return result;
}

void arena_reset(Arena *arena) {
  POISON(arena->memory, arena->used);
  arena->used = 0;
}

void arena_release(Arena *arena) {
  UNPOISON(arena->memory, arena->capacity);
  *arena = (Arena){0};
}
