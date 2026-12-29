#pragma once

#include "base/types.h"

constexpr u64 HASH_SEED = 0xcbf29ce484222325;

[[nodiscard]] u64 hash_number(u64 hash, u64 value);
[[nodiscard]] u64 hash_float(u64 hash, f32 value);
[[nodiscard]] u64 hash_bytes(u64 hash, void const *data, usize size);
