#include "base/guard.h"
#include "base/profile.h"
#include "base/types.h"

#ifdef PROFILE
static constexpr int ZONES = 2;
#else
static constexpr int ZONES = 0;
#endif

static int begun;
static int ended;

static Zone begin(Zone_Place const *place) {
  GUARD(place->name != nullptr && place->line > 0);
  begun += 1;
  return (Zone){.id = (u32)begun, .active = 1};
}

static void end(Zone zone) {
  GUARD(zone.id == (u32)(begun - ended));
  ended += 1;
}

static void run_two_zones(void) {
  PROFILE_ZONE("Outside");
  {
    PROFILE_ZONE("Inside");
    GUARD(begun == ZONES && ended == 0);
  }
  GUARD(ended == ZONES / 2);
}

static void test_zones_end_with_their_scope_and_exist_only_in_profile_builds(void) {
  profiler_set((Profiler){.begin = begin, .end = end});
  run_two_zones();
  profiler_set((Profiler){});
  GUARD(begun == ZONES && ended == ZONES);
}

static void test_zones_without_a_profiler_do_nothing(void) {
  int const before = begun;
  PROFILE_ZONE("Nobody listens");
  GUARD(begun == before);
}

int main(void) {
  test_zones_end_with_their_scope_and_exist_only_in_profile_builds();
  test_zones_without_a_profiler_do_nothing();
  return 0;
}
