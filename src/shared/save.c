#include "shared/save.h"

#include "base/types.h"

bool save_upgrade(Save_Steps steps, u32 version, Bytes data, Save_Buffer buffer) {
  if (version < 1 || version > steps.count || data.count != slice_at(steps, version - 1).size) {
    return false;
  }
  for (usize index = 0; index < steps.count; index++) {
    GUARD(slice_at(steps, index).size <= buffer.size);
  }
  __builtin_memcpy(buffer.data, data.data, data.count);
  for (usize index = version - 1; index + 1 < steps.count; index++) {
    slice_at(steps, index).upgrade(buffer.data);
  }
  return true;
}
