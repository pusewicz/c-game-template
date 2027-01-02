#pragma once

#include "base/types.h"

typedef struct {
  char const *name;
  char const *function;
  char const *file;
  u32 line;
  u32 color;
} Zone_Place;

typedef struct {
  u32 id;
  i32 active;
  u64 connection;
} Zone;

typedef struct {
  Zone (*begin)(Zone_Place const *place);
  void (*end)(Zone zone);
} Profiler;

void profiler_set(Profiler profiler);
Zone zone_begin(Zone_Place const *place);
void zone_end(Zone const *zone);

#ifdef PROFILE
#include "base/defer.h"

#define PROFILE_JOIN(name, line) name##line
#define PROFILE_NAME(name, line) PROFILE_JOIN(name, line)
#define PROFILE_ZONE(text)                                                                         \
  static Zone_Place const PROFILE_NAME(zone_place_, __LINE__) = {                                  \
      .name = (text), .function = __func__, .file = __FILE__, .line = __LINE__};                   \
  [[maybe_unused]] DEFER(zone_end) Zone const PROFILE_NAME(zone_, __LINE__) =                      \
      zone_begin(&PROFILE_NAME(zone_place_, __LINE__))
#else
#define PROFILE_ZONE(text) static_assert(sizeof(text) > 1)
#endif
