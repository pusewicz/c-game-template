// flags: -O1 -fsanitize=address,undefined,integer,implicit-conversion -fno-sanitize-recover=all
// expect: out of bounds
#include "base/guard.h"
typedef struct {
  int count;
  int *items COUNTED_BY(count);
} List;
int main(int argc, char **argv) {
  (void)argv;
  int storage[8] = {0};
  List list = {.count = 4, .items = storage};
  return list.items[argc + 3];
}
