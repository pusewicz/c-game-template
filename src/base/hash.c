#include "base/hash.h"

#include "base/guard.h"
#include "base/types.h"

static constexpr u64 HASH_PRIME = 0x100000001b3;

WRAPS u64 hash_number(u64 hash, u64 value) {
  return (hash ^ value) * HASH_PRIME;
}

u64 hash_float(u64 hash, f32 value) {
  u32 bits;
  __builtin_memcpy(&bits, &value, sizeof bits);
  return hash_number(hash, bits);
}

u64 hash_bytes(u64 hash, void const *data, usize size) {
  u8 const *bytes = data;
  for (usize index = 0; index < size; index++) {
    hash = hash_number(hash, bytes[index]);
  }
  return hash;
}
