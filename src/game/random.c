#include "game/random.h"

#include "base/guard.h"
#include "base/types.h"

WRAPS u64 random_next(Random *random) {
  random->state += 0x9e3779b97f4a7c15;
  u64 value = random->state;
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9;
  value = (value ^ (value >> 27)) * 0x94d049bb133111eb;
  return value ^ (value >> 31);
}

int random_index(Random *random, int count) {
  GUARD(count > 0);
  return (int)(random_next(random) % (u64)count);
}
