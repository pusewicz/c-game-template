#pragma once

#include "base/bytes.h"

// TODO-UPDATE-COMMENT: There is no beep now. The list is empty
// ---
// GAME: replace the beep with your sounds.
typedef enum Sound {
  SOUND_COUNT,
} Sound;

[[nodiscard]] ByteFiles sound_files(void);
