#pragma once

#include "base/guard.h"

#define variant_get(variant, KIND, member)                                                         \
  ((void)variant_check((variant)->kind == (KIND), __FILE__, __LINE__,                              \
                       "The variant is not " #KIND),                                               \
   &(variant)->as.member)

static inline void variant_check(bool matches, char const *file, int line, char const *message) {
  if (!matches) {
    guard_failed(file, line, message);
  }
}
