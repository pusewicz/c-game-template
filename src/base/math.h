#pragma once

#include "base/types.h"
#include "base/vector.h"

typedef struct {
  Vec4 columns[4];
} Mat4;

typedef struct {
  f32 x;
  f32 y;
  f32 z;
  f32 w;
} Quat;

static constexpr Mat4 MAT4_IDENTITY = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
static constexpr Quat QUAT_IDENTITY = {0, 0, 0, 1};

[[nodiscard]] Mat4 mat4_from_move(Vec3 move);
[[nodiscard]] Mat4 mat4_from_quat(Quat turn);
[[nodiscard]] Mat4 mat4_from_scale(Vec3 scale);
[[nodiscard]] Mat4 mat4_multiply(Mat4 a, Mat4 b);
[[nodiscard]] Vec4 mat4_transform(Mat4 a, Vec4 b);
[[nodiscard]] Mat4 mat4_transpose(Mat4 a);
[[nodiscard]] Mat4 mat4_inverse(Mat4 a);

[[nodiscard]] Mat4 mat4_look_at(Vec3 eye, Vec3 target, Vec3 up);
[[nodiscard]] Mat4 mat4_perspective(f32 angle, f32 aspect, f32 first_depth, f32 last_depth);
[[nodiscard]] Mat4 mat4_orthographic(Vec2 low, Vec2 high, f32 first_depth, f32 last_depth);

[[nodiscard]] Quat quat_from_axis(Vec3 axis, f32 angle);
[[nodiscard]] Quat quat_from_mat4(Mat4 turn);
[[nodiscard]] Quat quat_multiply(Quat a, Quat b);
[[nodiscard]] Vec3 quat_rotate(Quat a, Vec3 b);
[[nodiscard]] Quat quat_inverse(Quat a);
[[nodiscard]] Quat quat_normalize(Quat a);
[[nodiscard]] Quat quat_mix(Quat a, Quat b, f32 fraction);
[[nodiscard]] f32 quat_dot(Quat a, Quat b);

#define MATH_VECTOR(name, value)                                                                   \
  _Generic((value), Vec2: vec2_##name, Vec3: vec3_##name, Vec4: vec4_##name)
#define MATH_VECTOR_OR_QUAT(name, value)                                                           \
  _Generic((value), Vec2: vec2_##name, Vec3: vec3_##name, Vec4: vec4_##name, Quat: quat_##name)

#define MATH_PRODUCT(a, b)                                                                         \
  _Generic((a),                                                                                    \
      Vec2: vec2_multiply,                                                                         \
      Vec3: vec3_multiply,                                                                         \
      Vec4: vec4_multiply,                                                                         \
      Quat: _Generic((b), Vec3: quat_rotate, default: quat_multiply),                              \
      Mat4: _Generic((b), Vec4: mat4_transform, default: mat4_multiply))

#define math_equal(a, ...) MATH_VECTOR(equal, a)((a), (__VA_ARGS__))
#define math_add(a, ...) MATH_VECTOR(add, a)((a), (__VA_ARGS__))
#define math_subtract(a, ...) MATH_VECTOR(subtract, a)((a), (__VA_ARGS__))
#define math_scale(a, factor) MATH_VECTOR(scale, a)((a), (factor))
#define math_divide(a, divisor) MATH_VECTOR(divide, a)((a), (divisor))
#define math_length(...) MATH_VECTOR(length, (__VA_ARGS__))(__VA_ARGS__)
#define math_dot(a, ...) MATH_VECTOR_OR_QUAT(dot, a)((a), (__VA_ARGS__))
#define math_normalize(...) MATH_VECTOR_OR_QUAT(normalize, (__VA_ARGS__))(__VA_ARGS__)
#define math_mix(a, b, fraction) MATH_VECTOR_OR_QUAT(mix, a)((a), (b), (fraction))
#define math_inverse(a) _Generic((a), Mat4: mat4_inverse, Quat: quat_inverse)(a)

#define math_multiply(a, ...) MATH_PRODUCT(a, (__VA_ARGS__))((a), (__VA_ARGS__))
