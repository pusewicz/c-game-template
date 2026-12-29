// flags: -O1 -fsanitize=address,undefined,integer,implicit-conversion -fno-sanitize-recover=all
// expect: use-after-poison
#include "base/arena.c"
#include "base/guard.c"
static alignas(ARENA_ALIGN) unsigned char memory[256];
int main(int argc, char **argv) {
  (void)argv;
  Arena arena = arena_make(memory, sizeof memory);
  char *first = arena_push(&arena, 16);
  if (first == nullptr) {
    return 0;
  }
  first[argc + 15] = 1;
  return 0;
}
