#pragma once

#include "base/slice.h"

DEFINE_SLICE(Bytes, u8 const);
DEFINE_SLICE(Byte_Files, Bytes const);
DEFINE_SLICE(Chars, char const);

static inline Chars chars_from(char const *text) {
  usize count = 0;
  while (text[count] != '\0') {
    count += 1;
  }
  return (Chars){.count = count, .data = text};
}
