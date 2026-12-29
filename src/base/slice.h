#pragma once

#include "base/guard.h"
#include "base/types.h"

#define DEFINE_SLICE(Name, Type)                                                                   \
  typedef struct {                                                                                 \
    usize count;                                                                                   \
    typeof(Type) *data COUNTED_BY(count);                                                          \
  } Name

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

#define slice_of(Name, array) ((Name){.count = ARRAY_COUNT(array), .data = (array)})

#define slice_at(slice, index)                                                                     \
  ((slice).data[slice_index((index), (slice).count, __FILE__, __LINE__)])

#define slice_range(slice, from, to)                                                               \
  ((typeof(slice)){.count = slice_length((from), (to), (slice).count, __FILE__, __LINE__),         \
                   .data = (from) == 0 ? (slice).data : (slice).data + (from)})

#define slice_from(slice, from) slice_range(slice, from, (slice).count)

static inline usize slice_index(usize index, usize count, char const *file, int line) {
  if (index >= count) {
    guard_failed(file, line, "The index is outside of the slice");
  }
  return index;
}

static inline usize slice_length(usize from, usize to, usize count, char const *file, int line) {
  if (from > to || to > count) {
    guard_failed(file, line, "The range is outside of the slice");
  }
  return to - from;
}
