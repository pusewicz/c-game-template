#pragma once

#include "base/bytes.h"

// GAME: replace the beep with your sounds.
typedef enum Sound {
  SOUND_BEEP,
  SOUND_COUNT,
} Sound;

[[nodiscard]] Byte_Files sound_files(void);
