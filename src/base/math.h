#pragma once

#include "base/real.h"
#include "base/types.h"
#include "base/vector.h"

#if defined(__ARM_NEON) && !defined(HANDMADE_MATH_NO_SIMD)
#include <arm_neon.h>
#undef vfmaq_f32
#undef vfmaq_laneq_f32
#define vfmaq_f32(sum, a, b) vaddq_f32((sum), vmulq_f32((a), (b)))
#define vfmaq_laneq_f32(sum, a, b, lane) vaddq_f32((sum), vmulq_laneq_f32((a), (b), lane))
#endif

#define HANDMADE_MATH_USE_RADIANS
#define HANDMADE_MATH_PROVIDE_MATH_FUNCTIONS
#define HMM_SINF real_sin
#define HMM_COSF real_cos
#define HMM_TANF real_tan
#define HMM_ACOSF real_acos
#define HMM_SQRTF __builtin_sqrtf
#include <HandmadeMath.h>

#if defined(__ARM_NEON) && !defined(HANDMADE_MATH_NO_SIMD)
#undef vfmaq_f32
#undef vfmaq_laneq_f32
#endif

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

static_assert(sizeof(Mat4) == sizeof(HMM_Mat4));

static inline HMM_Vec3 hmm_vec3(Vec3 a) {
  return HMM_V3(a.x, a.y, a.z);
}

static inline HMM_Quat hmm_quat(Quat a) {
  return HMM_Q(a.x, a.y, a.z, a.w);
}

static inline HMM_Mat4 hmm_mat4(Mat4 a) {
  HMM_Mat4 result;
  __builtin_memcpy(&result, &a, sizeof result);
  return result;
}

static inline Quat quat_from_hmm(HMM_Quat a) {
  return (Quat){a.X, a.Y, a.Z, a.W};
}

static inline Mat4 mat4_from_hmm(HMM_Mat4 a) {
  Mat4 result;
  __builtin_memcpy(&result, &a, sizeof result);
  return result;
}

[[nodiscard]] static inline Mat4 mat4_from_move(Vec3 move) {
  return mat4_from_hmm(HMM_Translate(hmm_vec3(move)));
}

[[nodiscard]] static inline Mat4 mat4_from_quat(Quat turn) {
  return mat4_from_hmm(HMM_QToM4(hmm_quat(turn)));
}

[[nodiscard]] static inline Mat4 mat4_from_scale(Vec3 scale) {
  return mat4_from_hmm(HMM_Scale(hmm_vec3(scale)));
}

[[nodiscard]] static inline Mat4 mat4_multiply(Mat4 a, Mat4 b) {
  return mat4_from_hmm(HMM_MulM4(hmm_mat4(a), hmm_mat4(b)));
}

[[nodiscard]] static inline Vec4 mat4_transform(Mat4 a, Vec4 b) {
  HMM_Vec4 const result = HMM_MulM4V4(hmm_mat4(a), HMM_V4(b.x, b.y, b.z, b.w));
  return (Vec4){result.X, result.Y, result.Z, result.W};
}

[[nodiscard]] static inline Mat4 mat4_transpose(Mat4 a) {
  return mat4_from_hmm(HMM_TransposeM4(hmm_mat4(a)));
}

[[nodiscard]] static inline Mat4 mat4_inverse(Mat4 a) {
  return mat4_from_hmm(HMM_InvGeneralM4(hmm_mat4(a)));
}

[[nodiscard]] static inline Mat4 mat4_look_at(Vec3 eye, Vec3 target, Vec3 up) {
  return mat4_from_hmm(HMM_LookAt_RH(hmm_vec3(eye), hmm_vec3(target), hmm_vec3(up)));
}

[[nodiscard]] static inline Mat4 mat4_perspective(f32 angle, f32 aspect, f32 first_depth,
                                                  f32 last_depth) {
  return mat4_from_hmm(HMM_Perspective_RH_ZO(angle, aspect, first_depth, last_depth));
}

[[nodiscard]] static inline Mat4 mat4_orthographic(Vec2 low, Vec2 high, f32 first_depth,
                                                   f32 last_depth) {
  return mat4_from_hmm(
      HMM_Orthographic_RH_ZO(low.x, high.x, low.y, high.y, first_depth, last_depth));
}

[[nodiscard]] static inline Quat quat_from_axis(Vec3 axis, f32 angle) {
  return quat_from_hmm(HMM_QFromAxisAngle_RH(hmm_vec3(axis), angle));
}

[[nodiscard]] static inline Quat quat_from_mat4(Mat4 turn) {
  return quat_from_hmm(HMM_M4ToQ_RH(hmm_mat4(turn)));
}

[[nodiscard]] static inline Quat quat_multiply(Quat a, Quat b) {
  return quat_from_hmm(HMM_MulQ(hmm_quat(a), hmm_quat(b)));
}

[[nodiscard]] static inline Vec3 quat_rotate(Quat a, Vec3 b) {
  HMM_Vec3 const result = HMM_RotateV3Q(hmm_vec3(b), hmm_quat(a));
  return (Vec3){result.X, result.Y, result.Z};
}

[[nodiscard]] static inline Quat quat_inverse(Quat a) {
  return quat_from_hmm(HMM_InvQ(hmm_quat(a)));
}

[[nodiscard]] static inline f32 quat_dot(Quat a, Quat b) {
  return HMM_DotQ(hmm_quat(a), hmm_quat(b));
}

[[nodiscard]] static inline Quat quat_normalize(Quat a) {
  return quat_dot(a, a) == 0 ? QUAT_IDENTITY : quat_from_hmm(HMM_NormQ(hmm_quat(a)));
}

[[nodiscard]] static inline Quat quat_mix(Quat a, Quat b, f32 fraction) {
  return quat_from_hmm(HMM_SLerp(hmm_quat(a), fraction, hmm_quat(b)));
}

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
