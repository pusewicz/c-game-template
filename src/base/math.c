#include "base/math.h"

#include <game_handmade_math.h>

#include "base/types.h"
#include "base/vector.h"

static_assert(sizeof(Mat4) == sizeof(HMM_Mat4));

static HMM_Vec3 to_vec3(Vec3 a) {
  return HMM_V3(a.x, a.y, a.z);
}

static HMM_Quat to_quat(Quat a) {
  return HMM_Q(a.x, a.y, a.z, a.w);
}

static HMM_Mat4 to_mat4(Mat4 a) {
  HMM_Mat4 result;
  __builtin_memcpy(&result, &a, sizeof result);
  return result;
}

static Quat from_quat(HMM_Quat a) {
  return (Quat){a.X, a.Y, a.Z, a.W};
}

static Mat4 from_mat4(HMM_Mat4 a) {
  Mat4 result;
  __builtin_memcpy(&result, &a, sizeof result);
  return result;
}

Mat4 mat4_from_move(Vec3 move) {
  return from_mat4(HMM_Translate(to_vec3(move)));
}

Mat4 mat4_from_quat(Quat turn) {
  return from_mat4(HMM_QToM4(to_quat(turn)));
}

Mat4 mat4_from_scale(Vec3 scale) {
  return from_mat4(HMM_Scale(to_vec3(scale)));
}

Mat4 mat4_multiply(Mat4 a, Mat4 b) {
  return from_mat4(HMM_MulM4(to_mat4(a), to_mat4(b)));
}

Vec4 mat4_transform(Mat4 a, Vec4 b) {
  HMM_Vec4 const result = HMM_MulM4V4(to_mat4(a), HMM_V4(b.x, b.y, b.z, b.w));
  return (Vec4){result.X, result.Y, result.Z, result.W};
}

Mat4 mat4_transpose(Mat4 a) {
  return from_mat4(HMM_TransposeM4(to_mat4(a)));
}

Mat4 mat4_inverse(Mat4 a) {
  return from_mat4(HMM_InvGeneralM4(to_mat4(a)));
}

Mat4 mat4_look_at(Vec3 eye, Vec3 target, Vec3 up) {
  return from_mat4(HMM_LookAt_RH(to_vec3(eye), to_vec3(target), to_vec3(up)));
}

Mat4 mat4_perspective(f32 angle, f32 aspect, f32 first_depth, f32 last_depth) {
  return from_mat4(HMM_Perspective_RH_ZO(angle, aspect, first_depth, last_depth));
}

Mat4 mat4_orthographic(Vec2 low, Vec2 high, f32 first_depth, f32 last_depth) {
  return from_mat4(HMM_Orthographic_RH_ZO(low.x, high.x, low.y, high.y, first_depth, last_depth));
}

Quat quat_from_axis(Vec3 axis, f32 angle) {
  return from_quat(HMM_QFromAxisAngle_RH(to_vec3(axis), angle));
}

Quat quat_from_mat4(Mat4 turn) {
  return from_quat(HMM_M4ToQ_RH(to_mat4(turn)));
}

Quat quat_multiply(Quat a, Quat b) {
  return from_quat(HMM_MulQ(to_quat(a), to_quat(b)));
}

Vec3 quat_rotate(Quat a, Vec3 b) {
  HMM_Vec3 const result = HMM_RotateV3Q(to_vec3(b), to_quat(a));
  return (Vec3){result.X, result.Y, result.Z};
}

Quat quat_inverse(Quat a) {
  return from_quat(HMM_InvQ(to_quat(a)));
}

Quat quat_normalize(Quat a) {
  return quat_dot(a, a) == 0 ? QUAT_IDENTITY : from_quat(HMM_NormQ(to_quat(a)));
}

Quat quat_mix(Quat a, Quat b, f32 fraction) {
  return from_quat(HMM_SLerp(to_quat(a), fraction, to_quat(b)));
}

f32 quat_dot(Quat a, Quat b) {
  return HMM_DotQ(to_quat(a), to_quat(b));
}
