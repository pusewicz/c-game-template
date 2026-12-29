// flags: -O1 -fsanitize=address,undefined,integer,implicit-conversion -fno-sanitize-recover=all
// expect: implicit conversion
#include <stdint.h>
int main(int argc, char **argv) {
  (void)argv;
  int big = argc * 70000;
  uint16_t small = big;
  return small == 0;
}
