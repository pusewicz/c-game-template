// flags: -O1 -fsanitize=address,undefined,integer,implicit-conversion -fno-sanitize-recover=all
// expect: heap-use-after-free
#include <stdlib.h>
int main(void) {
  int *volatile value = malloc(sizeof *value);
  free(value);
  return *value;
}
