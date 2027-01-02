#include "engine/profiler/profiler.h"

#ifdef PROFILE

#include <stddef.h>
#include <tracy/TracyC.h>

#include "base/types.h"

typedef struct ___tracy_source_location_data TracyPlace;

static_assert(sizeof(ZonePlace) == sizeof(TracyPlace));
static_assert(offsetof(ZonePlace, name) == offsetof(TracyPlace, name));
static_assert(offsetof(ZonePlace, function) == offsetof(TracyPlace, function));
static_assert(offsetof(ZonePlace, file) == offsetof(TracyPlace, file));
static_assert(offsetof(ZonePlace, line) == offsetof(TracyPlace, line));
static_assert(offsetof(ZonePlace, color) == offsetof(TracyPlace, color));
static_assert(sizeof(Zone) == sizeof(TracyCZoneCtx));

static Zone begin(ZonePlace const *place) {
  TracyCZoneCtx const context = ___tracy_emit_zone_begin((TracyPlace const *)place, 1);
  return (Zone){.id = context.id, .active = context.active, .connection = context.connectionId};
}

static void end(Zone zone) {
  ___tracy_emit_zone_end(
      (TracyCZoneCtx){.id = zone.id, .active = zone.active, .connectionId = zone.connection});
}

Profiler profiler_tracy(void) {
  return (Profiler){.begin = begin, .end = end};
}

void profiler_mark_frame(void) {
  ___tracy_emit_frame_mark(nullptr);
}

#else

Profiler profiler_tracy(void) {
  return (Profiler){};
}

void profiler_mark_frame(void) {
}

#endif
