#pragma once

#include "base/real.h"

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
