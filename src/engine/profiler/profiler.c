#include "engine/profiler/profiler.h"

#ifdef PROFILE

#include <stddef.h>
#include <tracy/TracyC.h>

#include "base/types.h"

typedef struct ___tracy_source_location_data Tracy_Place;

static_assert(sizeof(Zone_Place) == sizeof(Tracy_Place));
static_assert(offsetof(Zone_Place, name) == offsetof(Tracy_Place, name));
static_assert(offsetof(Zone_Place, function) == offsetof(Tracy_Place, function));
static_assert(offsetof(Zone_Place, file) == offsetof(Tracy_Place, file));
static_assert(offsetof(Zone_Place, line) == offsetof(Tracy_Place, line));
static_assert(offsetof(Zone_Place, color) == offsetof(Tracy_Place, color));
static_assert(sizeof(Zone) == sizeof(TracyCZoneCtx));

static Zone begin(Zone_Place const *place) {
  TracyCZoneCtx const context = ___tracy_emit_zone_begin((Tracy_Place const *)place, 1);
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
