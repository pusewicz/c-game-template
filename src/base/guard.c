#include "base/guard.h"

#if __STDC_HOSTED__
#include <stdio.h>
#endif

static GuardHandler guard_handler;

void guard_set_handler(GuardHandler handler) {
  guard_handler = handler;
}

void guard_failed(char const *file, int line, char const *message) {
#if __STDC_HOSTED__
  (void)fprintf(stderr, "%s:%d: GUARD failed: %s\n", file, line, message);
#endif
  if (guard_handler != nullptr) {
    guard_handler(file, line, message);
  }
  __builtin_trap();
}
