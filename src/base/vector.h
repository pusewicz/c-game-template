#pragma once

#include "base/types.h"

typedef struct {
  f32 x;
  f32 y;
} Vec2;

typedef struct {
  int x;
  int y;
} Int2;

static inline int int_min(int a, int b) {
  return a < b ? a : b;
}

static inline int int_max(int a, int b) {
  return a > b ? a : b;
}

static inline int int_clamp(int value, int low, int high) {
  return int_max(low, int_min(value, high));
}

static inline f32 float_min(f32 a, f32 b) {
  return a < b ? a : b;
}

static inline f32 float_max(f32 a, f32 b) {
  return a > b ? a : b;
}

static inline f32 float_clamp(f32 value, f32 low, f32 high) {
  return float_max(low, float_min(value, high));
}

[[nodiscard]] static inline bool int2_equal(Int2 a, Int2 b) {
  return a.x == b.x && a.y == b.y;
}

[[nodiscard]] static inline bool vec2_equal(Vec2 a, Vec2 b) {
  return a.x == b.x && a.y == b.y;
}

static inline Vec2 vec2_from(Int2 value) {
  return (Vec2){(f32)value.x, (f32)value.y};
}

static inline Vec2 vec2_add(Vec2 a, Vec2 b) {
  return (Vec2){a.x + b.x, a.y + b.y};
}

static inline Vec2 vec2_subtract(Vec2 a, Vec2 b) {
  return (Vec2){a.x - b.x, a.y - b.y};
}

static inline Vec2 vec2_multiply(Vec2 a, Vec2 b) {
  return (Vec2){a.x * b.x, a.y * b.y};
}

static inline Vec2 vec2_scale(Vec2 a, f32 factor) {
  return (Vec2){a.x * factor, a.y * factor};
}

static inline Vec2 vec2_divide(Vec2 a, f32 divisor) {
  return (Vec2){a.x / divisor, a.y / divisor};
}

static inline Vec2 vec2_mix(Vec2 a, Vec2 b, f32 fraction) {
  return vec2_add(a, vec2_scale(vec2_subtract(b, a), fraction));
}

static inline Vec2 vec2_floor(Vec2 a) {
  return (Vec2){__builtin_floorf(a.x), __builtin_floorf(a.y)};
}

static inline Vec2 vec2_round(Vec2 a) {
  return (Vec2){__builtin_roundf(a.x), __builtin_roundf(a.y)};
}

static inline f32 vec2_length(Vec2 a) {
  return __builtin_sqrtf(a.x * a.x + a.y * a.y);
}

static inline Vec2 vec2_normalize(Vec2 a) {
  f32 const length = vec2_length(a);
  return length == 0 ? (Vec2){} : vec2_divide(a, length);
}
