#pragma once

#include "base/profile.h"

[[nodiscard]] Profiler profiler_tracy(void);
void profiler_mark_frame(void);
