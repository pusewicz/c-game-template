// flags: -O1 -fsanitize=address,undefined,integer,implicit-conversion -fno-sanitize-recover=all
// expect: unsigned integer overflow
#include <stddef.h>
int main(int argc, char **argv) {
  (void)argv;
  size_t count = (size_t)argc - 1;
  return count - 1 == 0;
}
