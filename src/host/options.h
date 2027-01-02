#pragma once

#include "base/types.h"
#include "engine/diagnostics/crash.h"

typedef struct {
  u64 seed;
  bool bot;
  bool mute;
  int frames;
  char const *record;
  f64 seconds;
  char const *replay;
  bool display;
  char const *data;
  TestCrash crash;
  bool crash_to_system;
} Options;

typedef enum OptionsResult {
  OPTIONS_START,
  OPTIONS_HELP,
  OPTIONS_WRONG,
} OptionsResult;

[[nodiscard]] Options options_default(void);
[[nodiscard]] OptionsResult options_parse(Options *options, int count, char *arguments[]);
void options_print_help(void);
