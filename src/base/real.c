#include "base/real.h"

#include <float.h>

#include "base/types.h"

static constexpr f64 HALF_PI_HIGH = 1.57079631090164184570e+00;
static constexpr f64 HALF_PI_LOW = 1.58932547735281966916e-08;
static constexpr f64 HALF_PI = 1.57079632679489661923e+00;
static constexpr f64 INVERSE_HALF_PI = 6.36619772367581382433e-01;
static constexpr f64 LN2_HIGH = 6.93147180369123816490e-01;
static constexpr f64 LN2_LOW = 1.90821492927058770002e-10;
static constexpr f64 INVERSE_LN2 = 1.44269504088896338700e+00;
static constexpr f64 HALF_SQRT2 = 7.07106781186547524401e-01;
static constexpr f32 LARGEST_ANGLE = 268435456.0f;
static constexpr f64 LARGEST_EXPONENT = 89;
static constexpr f64 SMALLEST_EXPONENT = -104;
static constexpr int MANTISSA_BITS = 52;
static constexpr int EXPONENT_BIAS = 1023;
static constexpr u64 MANTISSA_MASK = 0xfffffffffffff;

typedef struct {
  int quadrant;
  f64 rest;
} Reduced;

[[nodiscard]] static bool is_finite(f32 value) {
  return value >= -FLT_MAX && value <= FLT_MAX;
}

static Reduced reduce(f32 angle) {
  if (angle >= LARGEST_ANGLE || angle <= -LARGEST_ANGLE) {
    return (Reduced){};
  }
  f64 const wide = (f64)angle;
  f64 const turns = __builtin_floor(wide * INVERSE_HALF_PI + 0.5);
  f64 const quadrant = turns - 4 * __builtin_floor(turns / 4);
  return (Reduced){(int)quadrant, wide - turns * HALF_PI_HIGH - turns * HALF_PI_LOW};
}

static f64 sine(f64 x) {
  f64 const z = x * x;
  f64 const high = -0x1a00f9e2cae774p-65 + z * 0x16cd878c3b46a7p-71;
  f64 const cube = z * x;
  return x + cube * (-0x15555554cbac77p-55 + z * 0x111110896efbb2p-59) + cube * z * z * high;
}

static f64 cosine(f64 x) {
  f64 const z = x * x;
  f64 const high = -0x16c087e80f1e27p-62 + z * 0x199342e0ee5069p-68;
  return 1 + z * -0x1ffffffd0c5e81p-54 + z * z * 0x155553e1053a42p-57 + z * z * z * high;
}

static f32 wave(Reduced reduced) {
  f64 const value = reduced.quadrant % 2 == 0 ? sine(reduced.rest) : cosine(reduced.rest);
  return (f32)(reduced.quadrant < 2 ? value : -value);
}

f32 real_sin(f32 angle) {
  if (!is_finite(angle)) {
    return __builtin_nanf("");
  }
  return wave(reduce(angle));
}

f32 real_cos(f32 angle) {
  if (!is_finite(angle)) {
    return __builtin_nanf("");
  }
  Reduced reduced = reduce(angle);
  reduced.quadrant = (reduced.quadrant + 1) % 4;
  return wave(reduced);
}

f32 real_tan(f32 angle) {
  if (!is_finite(angle)) {
    return __builtin_nanf("");
  }
  Reduced const reduced = reduce(angle);
  f64 const sin = sine(reduced.rest);
  f64 const cos = cosine(reduced.rest);
  return (f32)(reduced.quadrant % 2 == 0 ? sin / cos : -cos / sin);
}

static f64 arc_sine(f64 x) {
  f64 const z = x * x;
  f64 const top = z * (1.6666586697e-01 + z * (-4.2743422091e-02 + z * -8.6563630030e-03));
  return x + x * (top / (1 + z * -7.0662963390e-01));
}

f32 real_acos(f32 value) {
  f64 const wide = (f64)value;
  f64 const size = __builtin_fabs(wide);
  if (!(size <= 1)) {
    return __builtin_nanf("");
  }
  if (size <= 0.5) {
    return (f32)(HALF_PI - arc_sine(wide));
  }
  f64 const angle = 2 * arc_sine(__builtin_sqrt((1 - size) / 2));
  return (f32)(wide > 0 ? angle : 2 * HALF_PI - angle);
}

static f64 exponential(f64 value) {
  if (value > LARGEST_EXPONENT) {
    return __builtin_inf();
  }
  if (value < SMALLEST_EXPONENT) {
    return 0;
  }
  f64 const steps = __builtin_floor(value * INVERSE_LN2 + 0.5);
  f64 const rest = value - steps * LN2_HIGH - steps * LN2_LOW;
  f64 sum = 1;
  for (int term = 13; term > 0; term--) {
    sum = 1 + sum * rest / term;
  }
  u64 const bits = (u64)((int)steps + EXPONENT_BIAS) << MANTISSA_BITS;
  f64 scale;
  __builtin_memcpy(&scale, &bits, sizeof scale);
  return sum * scale;
}

static f64 logarithm(f64 value) {
  u64 bits;
  __builtin_memcpy(&bits, &value, sizeof bits);
  int steps = (int)(bits >> MANTISSA_BITS) - EXPONENT_BIAS + 1;
  bits = (bits & MANTISSA_MASK) | (u64)(EXPONENT_BIAS - 1) << MANTISSA_BITS;
  f64 mantissa;
  __builtin_memcpy(&mantissa, &bits, sizeof mantissa);
  if (mantissa < HALF_SQRT2) {
    mantissa *= 2;
    steps -= 1;
  }
  f64 const f = mantissa - 1;
  f64 const half_square = 0.5 * f * f;
  f64 const s = f / (2 + f);
  f64 const z = s * s;
  f64 const w = z * z;
  f64 const even = w * (3.999999999940941908e-01 +
                        w * (2.222219843214978396e-01 + w * 1.531383769920937332e-01));
  f64 const odd = z * (6.666666666666735130e-01 +
                       w * (2.857142874366239149e-01 +
                            w * (1.818357216161805012e-01 + w * 1.479819860511658591e-01)));
  f64 const low = s * (half_square + even + odd) + steps * LN2_LOW;
  return steps * LN2_HIGH - ((half_square - low) - f);
}

f32 real_exp(f32 value) {
  return value != value ? value : (f32)exponential((f64)value);
}

f32 real_log(f32 value) {
  if (value == 0) {
    return -__builtin_inff();
  }
  if (value < 0 || value != value) {
    return __builtin_nanf("");
  }
  return is_finite(value) ? (f32)logarithm((f64)value) : value;
}

f32 real_pow(f32 value, f32 power) {
  if (power == 0 || value == 1) {
    return 1;
  }
  if (value != value || power != power) {
    return __builtin_nanf("");
  }
  f32 const size = __builtin_fabsf(value);
  bool const whole = __builtin_floorf(power) == power;
  bool const odd = whole && __builtin_floorf(power / 2) * 2 != power;
  if (value < 0 && !whole) {
    return __builtin_nanf("");
  }
  f64 result;
  if (size == 0) {
    result = power > 0 ? 0 : __builtin_inf();
  } else if (!is_finite(size)) {
    result = power > 0 ? __builtin_inf() : 0;
  } else if (!is_finite(power)) {
    result = size == 1 ? 1 : (size > 1) == (power > 0) ? __builtin_inf() : 0;
  } else {
    result = exponential((f64)power * logarithm((f64)size));
  }
  return (f32)(value < 0 && odd ? -result : result);
}
