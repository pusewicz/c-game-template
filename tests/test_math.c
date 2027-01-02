#include <inttypes.h>
#include <math.h>
#include <stdio.h>

#include "base/guard.h"
#include "base/hash.h"
#include "base/math.h"
#include "base/types.h"
#include "base/vector.h"
#include "game/random.h"

static constexpr u64 SAME_ON_EACH_SYSTEM = 0xb3d647906053f9c8;
static constexpr f32 QUARTER_TURN = 1.5707964f;

static bool near(f32 value, f32 expected) {
  return fabsf(value - expected) < 0.0001f;
}

static bool vec3_near(Vec3 value, Vec3 expected) {
  return near(value.x, expected.x) && near(value.y, expected.y) && near(value.z, expected.z);
}

static bool vec4_near(Vec4 value, Vec4 expected) {
  return vec3_near(vec3_from(value), vec3_from(expected)) && near(value.w, expected.w);
}

static bool mat4_near(Mat4 value, Mat4 expected) {
  for (int column = 0; column < 4; column++) {
    if (!vec4_near(value.columns[column], expected.columns[column])) {
      return false;
    }
  }
  return true;
}

static f32 random_number(Random *random) {
  return (f32)(random_index(random, 20'001) - 10'000) / 997;
}

static Vec3 random_vec3(Random *random) {
  f32 const x = random_number(random);
  f32 const y = random_number(random);
  return (Vec3){x, y, random_number(random)};
}

static Vec4 random_vec4(Random *random) {
  Vec3 const value = random_vec3(random);
  return vec4_from(value, random_number(random));
}

static Quat random_turn(Random *random) {
  Vec4 const value = random_vec4(random);
  return quat_normalize((Quat){value.x, value.y, value.z, value.w});
}

static Mat4 random_matrix(Random *random) {
  Mat4 matrix = {};
  for (int column = 0; column < 4; column++) {
    matrix.columns[column] = random_vec4(random);
  }
  return matrix;
}

static u64 hash_vec3(u64 hash, Vec3 value) {
  return hash_float(hash_float(hash_float(hash, value.x), value.y), value.z);
}

static u64 hash_vec4(u64 hash, Vec4 value) {
  return hash_float(hash_vec3(hash, vec3_from(value)), value.w);
}

static u64 hash_quat(u64 hash, Quat value) {
  return hash_vec4(hash, (Vec4){value.x, value.y, value.z, value.w});
}

static u64 hash_matrix(u64 hash, Mat4 matrix) {
  for (int column = 0; column < 4; column++) {
    hash = hash_vec4(hash, matrix.columns[column]);
  }
  return hash;
}

static void test_vectors_have_length_and_direction(void) {
  GUARD(vec3_equal(vec3_cross((Vec3){1, 0, 0}, (Vec3){0, 1, 0}), (Vec3){0, 0, 1}));
  GUARD(vec3_dot((Vec3){1, 2, 3}, (Vec3){4, 5, 6}) == 32);
  GUARD(vec4_dot((Vec4){1, 2, 3, 4}, (Vec4){5, 6, 7, 8}) == 70);
  GUARD(vec3_length((Vec3){2, 3, 6}) == 7);
  GUARD(vec3_equal(vec3_normalize((Vec3){0, 0, 5}), (Vec3){0, 0, 1}));
  GUARD(vec3_equal(vec3_normalize((Vec3){}), (Vec3){}));
  GUARD(vec4_equal(vec4_normalize((Vec4){}), (Vec4){}));
}

static void test_a_matrix_moves_turns_and_scales_a_point(void) {
  Quat const turn = quat_from_axis((Vec3){0, 0, 1}, QUARTER_TURN);
  Mat4 const move = mat4_from_move((Vec3){1, 2, 3});
  Mat4 const size = mat4_from_scale((Vec3){2, 2, 2});
  Mat4 const all = mat4_multiply(move, mat4_multiply(mat4_from_quat(turn), size));
  GUARD(vec4_near(mat4_transform(all, (Vec4){1, 0, 0, 1}), (Vec4){1, 4, 3, 1}));
  GUARD(mat4_near(mat4_multiply(all, mat4_inverse(all)), MAT4_IDENTITY));
  GUARD(mat4_transpose(move).columns[0].w == 1 && mat4_transpose(move).columns[2].w == 3);
}

static void test_a_quaternion_turns_a_vector(void) {
  Vec3 const right = {1, 0, 0};
  Vec3 const up = {0, 1, 0};
  Quat const turn = quat_from_axis((Vec3){0, 0, 1}, QUARTER_TURN);
  GUARD(vec3_near(quat_rotate(turn, right), up));
  GUARD(vec3_near(quat_rotate(quat_multiply(turn, turn), right), (Vec3){-1, 0, 0}));
  GUARD(vec3_near(quat_rotate(quat_inverse(turn), up), right));
  GUARD(vec3_near(quat_rotate(quat_from_mat4(mat4_from_quat(turn)), right), up));
  GUARD(vec3_near(quat_rotate(quat_mix(QUAT_IDENTITY, turn, 0.5f), right),
                  vec3_normalize((Vec3){1, 1, 0})));
  GUARD(quat_dot(quat_normalize((Quat){}), QUAT_IDENTITY) == 1);
}

static void test_the_near_and_far_limits_have_depth_zero_and_one(void) {
  Mat4 const perspective = mat4_perspective(1, 1.5f, 0.5f, 100);
  Vec4 const front = mat4_transform(perspective, (Vec4){0, 0, -0.5f, 1});
  Vec4 const back = mat4_transform(perspective, (Vec4){0, 0, -100, 1});
  GUARD(near(front.z / front.w, 0) && near(back.z / back.w, 1));
  Mat4 const flat = mat4_orthographic((Vec2){0, 0}, (Vec2){320, 180}, 1, 10);
  GUARD(vec4_near(mat4_transform(flat, (Vec4){0, 0, -1, 1}), (Vec4){-1, -1, 0, 1}));
  GUARD(vec4_near(mat4_transform(flat, (Vec4){320, 180, -10, 1}), (Vec4){1, 1, 1, 1}));
}

static void test_a_camera_looks_along_minus_z(void) {
  Mat4 const camera = mat4_look_at((Vec3){5, 0, 0}, (Vec3){}, (Vec3){0, 1, 0});
  GUARD(vec4_near(mat4_transform(camera, (Vec4){0, 0, 0, 1}), (Vec4){0, 0, -5, 1}));
  GUARD(vec4_near(mat4_transform(camera, (Vec4){5, 1, 0, 1}), (Vec4){0, 1, 0, 1}));
}

static void test_the_short_names_choose_the_type(void) {
  Vec2 const flat = {3, 4};
  Vec3 const a = {1, 2, 2};
  Vec4 const b = {1, 2, 3, 1};
  Quat const turn = quat_from_axis((Vec3){0, 0, 1}, QUARTER_TURN);
  Mat4 const move = mat4_from_move(a);
  GUARD(math_length(flat) == 5 && math_length(a) == 3 && math_dot(b, b) == 15);
  GUARD(math_equal(math_add(a, a), math_scale(a, 2)));
  GUARD(math_equal(math_subtract(b, b), (Vec4){}));
  GUARD(math_equal(math_divide(flat, 2), math_mix((Vec2){}, flat, 0.5f)));
  GUARD(math_equal(math_multiply(a, a), (Vec3){1, 4, 4}));
  GUARD(math_equal(math_multiply(move, b), mat4_transform(move, b)));
  GUARD(mat4_near(math_multiply(move, math_inverse(move)), MAT4_IDENTITY));
  GUARD(math_equal(math_multiply(turn, a), quat_rotate(turn, a)));
  GUARD(near(math_dot(math_multiply(turn, math_inverse(turn)), QUAT_IDENTITY), 1));
  GUARD(near(math_length(math_normalize(a)), 1));
}

static void test_each_system_gives_the_same_bits(void) {
  Random random = {.state = 7};
  u64 hash = HASH_SEED;
  for (int round = 0; round < 2000; round++) {
    Mat4 const a = random_matrix(&random);
    Mat4 const b = random_matrix(&random);
    Vec4 const v = random_vec4(&random);
    Vec3 const u = random_vec3(&random);
    Quat const p = random_turn(&random);
    Quat const q = random_turn(&random);
    hash = hash_matrix(hash, mat4_multiply(a, b));
    hash = hash_vec4(hash, mat4_transform(a, v));
    hash = hash_matrix(hash, mat4_transpose(a));
    hash = hash_matrix(hash, mat4_inverse(a));
    hash = hash_matrix(hash, mat4_from_quat(p));
    hash = hash_matrix(hash, mat4_look_at(u, vec3_from(v), (Vec3){0, 1, 0}));
    hash = hash_float(hash, vec4_dot(v, a.columns[0]));
    hash = hash_vec4(hash, vec4_normalize(v));
    hash = hash_vec3(hash, vec3_normalize(vec3_cross(u, vec3_from(v))));
    hash = hash_quat(hash, quat_multiply(p, q));
    hash = hash_quat(hash, quat_inverse(p));
    hash = hash_quat(hash, quat_mix(p, q, 0.3f));
    hash = hash_quat(hash, quat_from_axis(vec3_normalize(u), v.x));
    hash = hash_quat(hash, quat_from_mat4(mat4_from_quat(p)));
    hash = hash_vec3(hash, quat_rotate(p, u));
    hash = hash_float(hash, quat_dot(p, q));
  }
  hash = hash_matrix(hash, mat4_perspective(1, 1.5f, 0.5f, 100));
  hash = hash_matrix(hash, mat4_orthographic((Vec2){-3, -2}, (Vec2){7, 5}, 0.1f, 90));
  if (hash != SAME_ON_EACH_SYSTEM) {
    (void)fprintf(stderr, "The hash is 0x%016" PRIx64 "\n", hash);
  }
  GUARD(hash == SAME_ON_EACH_SYSTEM);
}

int main(void) {
  test_vectors_have_length_and_direction();
  test_a_matrix_moves_turns_and_scales_a_point();
  test_a_quaternion_turns_a_vector();
  test_the_near_and_far_limits_have_depth_zero_and_one();
  test_a_camera_looks_along_minus_z();
  test_the_short_names_choose_the_type();
  test_each_system_gives_the_same_bits();
  return 0;
}
