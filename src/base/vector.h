#pragma once

#include "base/types.h"

typedef struct {
  f32 x;
  f32 y;
} Vec2;

typedef struct {
  f32 x;
  f32 y;
  f32 z;
} Vec3;

typedef struct {
  f32 x;
  f32 y;
  f32 z;
  f32 w;
} Vec4;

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

static inline f32 vec2_dot(Vec2 a, Vec2 b) {
  return a.x * b.x + a.y * b.y;
}

static inline f32 vec2_length(Vec2 a) {
  return __builtin_sqrtf(vec2_dot(a, a));
}

static inline Vec2 vec2_normalize(Vec2 a) {
  f32 const length = vec2_length(a);
  return length == 0 ? (Vec2){} : vec2_divide(a, length);
}

[[nodiscard]] static inline bool vec3_equal(Vec3 a, Vec3 b) {
  return a.x == b.x && a.y == b.y && a.z == b.z;
}

static inline Vec3 vec3_from(Vec4 value) {
  return (Vec3){value.x, value.y, value.z};
}

static inline Vec3 vec3_add(Vec3 a, Vec3 b) {
  return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z};
}

static inline Vec3 vec3_subtract(Vec3 a, Vec3 b) {
  return (Vec3){a.x - b.x, a.y - b.y, a.z - b.z};
}

static inline Vec3 vec3_multiply(Vec3 a, Vec3 b) {
  return (Vec3){a.x * b.x, a.y * b.y, a.z * b.z};
}

static inline Vec3 vec3_scale(Vec3 a, f32 factor) {
  return (Vec3){a.x * factor, a.y * factor, a.z * factor};
}

static inline Vec3 vec3_divide(Vec3 a, f32 divisor) {
  return (Vec3){a.x / divisor, a.y / divisor, a.z / divisor};
}

static inline Vec3 vec3_mix(Vec3 a, Vec3 b, f32 fraction) {
  return vec3_add(a, vec3_scale(vec3_subtract(b, a), fraction));
}

static inline f32 vec3_dot(Vec3 a, Vec3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline Vec3 vec3_cross(Vec3 a, Vec3 b) {
  return (Vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static inline f32 vec3_length(Vec3 a) {
  return __builtin_sqrtf(vec3_dot(a, a));
}

static inline Vec3 vec3_normalize(Vec3 a) {
  f32 const length = vec3_length(a);
  return length == 0 ? (Vec3){} : vec3_divide(a, length);
}

[[nodiscard]] static inline bool vec4_equal(Vec4 a, Vec4 b) {
  return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

static inline Vec4 vec4_from(Vec3 value, f32 w) {
  return (Vec4){value.x, value.y, value.z, w};
}

static inline Vec4 vec4_add(Vec4 a, Vec4 b) {
  return (Vec4){a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}

static inline Vec4 vec4_subtract(Vec4 a, Vec4 b) {
  return (Vec4){a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}

static inline Vec4 vec4_multiply(Vec4 a, Vec4 b) {
  return (Vec4){a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w};
}

static inline Vec4 vec4_scale(Vec4 a, f32 factor) {
  return (Vec4){a.x * factor, a.y * factor, a.z * factor, a.w * factor};
}

static inline Vec4 vec4_divide(Vec4 a, f32 divisor) {
  return (Vec4){a.x / divisor, a.y / divisor, a.z / divisor, a.w / divisor};
}

static inline Vec4 vec4_mix(Vec4 a, Vec4 b, f32 fraction) {
  return vec4_add(a, vec4_scale(vec4_subtract(b, a), fraction));
}

static inline f32 vec4_dot(Vec4 a, Vec4 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

static inline f32 vec4_length(Vec4 a) {
  return __builtin_sqrtf(vec4_dot(a, a));
}

static inline Vec4 vec4_normalize(Vec4 a) {
  f32 const length = vec4_length(a);
  return length == 0 ? (Vec4){} : vec4_divide(a, length);
}
