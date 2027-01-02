#pragma once

#include "base/guard.h"
#include "base/types.h"

[[nodiscard]] static inline bool generation_is_live(u32 generation) {
  return generation % 2 == 1;
}

#define DEFINE_ID(Name)                                                                            \
  typedef struct {                                                                                 \
    u32 value;                                                                                     \
  } Name

#define DEFINE_POOL(Name, name, LIMIT)                                                             \
  typedef struct {                                                                                 \
    u32 index;                                                                                     \
    u32 generation;                                                                                \
  } Name##Id;                                                                                      \
                                                                                                   \
  typedef struct {                                                                                 \
    u32 used;                                                                                      \
    u32 free_count;                                                                                \
    u32 free[LIMIT];                                                                               \
    u32 generations[LIMIT];                                                                        \
  } Name##Pool;                                                                                    \
                                                                                                   \
  [[nodiscard, maybe_unused]]                                                                      \
  static inline bool name##_is_live(Name##Pool const *pool, Name##Id id) {                         \
    return id.index < (LIMIT) && generation_is_live(id.generation) &&                              \
           pool->generations[id.index] == id.generation;                                           \
  }                                                                                                \
                                                                                                   \
  [[nodiscard, maybe_unused]]                                                                      \
  static inline Name##Id name##_acquire(Name##Pool *pool) {                                        \
    u32 index = pool->used;                                                                        \
    if (pool->free_count > 0) {                                                                    \
      pool->free_count -= 1;                                                                       \
      index = pool->free[pool->free_count];                                                        \
    } else if (index < (LIMIT)) {                                                                  \
      pool->used += 1;                                                                             \
    } else {                                                                                       \
      return (Name##Id){};                                                                         \
    }                                                                                              \
    pool->generations[index] += 1;                                                                 \
    return (Name##Id){.index = index, .generation = pool->generations[index]};                     \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]]                                                                                 \
  static inline void name##_release(Name##Pool *pool, Name##Id id) {                               \
    GUARD(name##_is_live(pool, id));                                                               \
    pool->generations[id.index] += 1;                                                              \
    pool->free[pool->free_count] = id.index;                                                       \
    pool->free_count += 1;                                                                         \
  }                                                                                                \
                                                                                                   \
  [[nodiscard, maybe_unused]]                                                                      \
  static inline u32 name##_index(Name##Pool const *pool, Name##Id id) {                            \
    GUARD(name##_is_live(pool, id));                                                               \
    return id.index;                                                                               \
  }                                                                                                \
  static_assert((LIMIT) > 0)
