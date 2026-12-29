#pragma once

#include "base/types.h"
#include "shared/input.h"

enum {
  VOLUME_STEPS = 10
};

typedef enum Volume : u8 {
  VOLUME_MASTER,
  VOLUME_EFFECTS,
  VOLUME_MUSIC,
  VOLUME_INTERFACE,
  VOLUME_COUNT,
} Volume;

typedef enum Language : u8 {
  LANGUAGE_ENGLISH,
  LANGUAGE_GERMAN,
  LANGUAGE_COUNT,
} Language;

typedef struct {
  int volumes[VOLUME_COUNT];
  bool full_screen;
  Language language;
  int keys[ACTION_COUNT];
  int buttons[ACTION_COUNT];
} Settings;

[[nodiscard]] Settings settings_default(void);
[[nodiscard]] bool settings_equal(Settings const *a, Settings const *b);
