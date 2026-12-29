#include <string.h>

#include "base/arena.h"
#include "base/types.h"

static alignas(ARENA_ALIGN) unsigned char memory[256];

static void test_allocations_are_aligned_and_separate(void) {
  Arena arena = arena_make(memory, sizeof memory);
  unsigned char *first = arena_push(&arena, 5);
  unsigned char *second = arena_push(&arena, 5);
  GUARD(first != nullptr && second != nullptr);
  GUARD((uptr)second % ARENA_ALIGN == 0);
  memset(first, 1, 5);
  memset(second, 2, 5);
  GUARD(first[4] == 1);
  arena_release(&arena);
}

static void test_full_arena_returns_null(void) {
  Arena arena = arena_make(memory, sizeof memory);
  GUARD(arena_push(&arena, sizeof memory + 1) == nullptr);
  GUARD(arena_push(&arena, SIZE_MAX) == nullptr);
  arena_release(&arena);
}

static void test_reset_reuses_memory(void) {
  Arena arena = arena_make(memory, sizeof memory);
  void *before = arena_push(&arena, 32);
  arena_reset(&arena);
  GUARD(arena_push(&arena, 32) == before);
  arena_release(&arena);
}

int main(void) {
  test_allocations_are_aligned_and_separate();
  test_full_arena_returns_null();
  test_reset_reuses_memory();
  return 0;
}
