#include <game_handmade_math.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>

#include "base/guard.h"
#include "base/hash.h"
#include "base/types.h"
#include "game/random.h"

static constexpr u64 SAME_ON_EACH_SYSTEM = 0xa99e7eca82a1462e;

static bool near(f32 value, f32 expected) {
  return fabsf(value - expected) < 0.0001f;
}

static bool vec3_near(HMM_Vec3 value, HMM_Vec3 expected) {
  return near(value.X, expected.X) && near(value.Y, expected.Y) && near(value.Z, expected.Z);
}

static f32 random_number(Random *random) {
  return (f32)(random_index(random, 20'001) - 10'000) / 997;
}

static HMM_Vec4 random_vector(Random *random) {
  f32 const x = random_number(random);
  f32 const y = random_number(random);
  f32 const z = random_number(random);
  return HMM_V4(x, y, z, random_number(random));
}

static HMM_Mat4 random_matrix(Random *random) {
  HMM_Mat4 matrix = {};
  for (int column = 0; column < 4; column++) {
    matrix.Columns[column] = random_vector(random);
  }
  return matrix;
}

static u64 hash_four(u64 hash, f32 const numbers[4]) {
  for (int index = 0; index < 4; index++) {
    hash = hash_float(hash, numbers[index]);
  }
  return hash;
}

static u64 hash_matrix(u64 hash, HMM_Mat4 matrix) {
  for (int column = 0; column < 4; column++) {
    hash = hash_four(hash, matrix.Columns[column].Elements);
  }
  return hash;
}

static void test_a_matrix_moves_and_turns_a_point(void) {
  HMM_Mat4 const move = HMM_Translate(HMM_V3(1, 2, 3));
  HMM_Mat4 const turn = HMM_Rotate_RH(HMM_PI32 / 2, HMM_V3(0, 0, 1));
  HMM_Vec4 const point = HMM_MulM4V4(HMM_MulM4(move, turn), HMM_V4(1, 0, 0, 1));
  GUARD(vec3_near(point.XYZ, HMM_V3(1, 3, 3)));
  HMM_Quat const same_turn = HMM_QFromAxisAngle_RH(HMM_V3(0, 0, 1), HMM_PI32 / 2);
  GUARD(vec3_near(HMM_RotateV3Q(HMM_V3(1, 0, 0), same_turn), HMM_V3(0, 1, 0)));
  HMM_Quat const half = HMM_SLerp(HMM_Q(0, 0, 0, 1), 0.5f, same_turn);
  GUARD(
      vec3_near(HMM_RotateV3Q(HMM_V3(1, 0, 0), half), HMM_V3(HMM_SqrtF(0.5f), HMM_SqrtF(0.5f), 0)));
}

static void test_the_near_and_far_limits_have_depth_zero_and_one(void) {
  HMM_Mat4 const projection = HMM_Perspective_RH_ZO(1, 1.5f, 0.5f, 100);
  HMM_Vec4 const front = HMM_MulM4V4(projection, HMM_V4(0, 0, -0.5f, 1));
  HMM_Vec4 const back = HMM_MulM4V4(projection, HMM_V4(0, 0, -100, 1));
  GUARD(near(front.Z / front.W, 0) && near(back.Z / back.W, 1));
}

static void test_each_system_gives_the_same_bits(void) {
  Random random = {.state = 7};
  u64 hash = HASH_SEED;
  for (int round = 0; round < 2000; round++) {
    HMM_Mat4 const a = random_matrix(&random);
    HMM_Mat4 const b = random_matrix(&random);
    HMM_Vec4 const v = random_vector(&random);
    HMM_Quat const p = HMM_NormQ(HMM_QV4(random_vector(&random)));
    HMM_Quat const q = HMM_NormQ(HMM_QV4(random_vector(&random)));
    hash = hash_matrix(hash, HMM_MulM4(a, b));
    hash = hash_four(hash, HMM_MulM4V4(a, v).Elements);
    hash = hash_float(hash, HMM_DotV4(v, a.Columns[0]));
    hash = hash_four(hash, HMM_NormV4(v).Elements);
    hash = hash_matrix(hash, HMM_TransposeM4(a));
    hash = hash_matrix(hash, HMM_InvGeneralM4(a));
    hash = hash_four(hash, HMM_MulQ(p, q).Elements);
    hash = hash_four(hash, HMM_SLerp(p, 0.3f, q).Elements);
    hash = hash_four(hash, HMM_NLerp(p, 0.3f, q).Elements);
    hash = hash_matrix(hash, HMM_QToM4(p));
  }
  if (hash != SAME_ON_EACH_SYSTEM) {
    (void)fprintf(stderr, "The hash is 0x%016" PRIx64 "\n", hash);
  }
  GUARD(hash == SAME_ON_EACH_SYSTEM);
}

int main(void) {
  test_a_matrix_moves_and_turns_a_point();
  test_the_near_and_far_limits_have_depth_zero_and_one();
  test_each_system_gives_the_same_bits();
  return 0;
}
