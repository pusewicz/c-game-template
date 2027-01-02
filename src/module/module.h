#pragma once

#include "base/profile.h"
#include "base/types.h"
#include "shared/api.h"

#define MODULE_EXPORT [[gnu::visibility("default")]]

MODULE_EXPORT [[nodiscard]] u64 module_layout(void);
MODULE_EXPORT [[nodiscard]] Api module_api(Guard_Handler handler, Profiler profiler);
