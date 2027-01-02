#include "base/profile.h"

static Profiler current;

void profiler_set(Profiler profiler) {
  current = profiler;
}

Zone zone_begin(Zone_Place const *place) {
  return current.begin == nullptr ? (Zone){} : current.begin(place);
}

void zone_end(Zone const *zone) {
  if (current.end != nullptr) {
    current.end(*zone);
  }
}
