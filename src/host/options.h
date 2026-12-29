#pragma once

#include "base/types.h"
#include "engine/diagnostics/crash.h"

typedef struct {
  u64 seed;
  bool bot;
  bool mute;
  int frames;
  char const *record;
  f64 from;
  f64 seconds;
  int width;
  int height;
  bool paused;
  char const *replay;
  bool display;
  char const *data;
  Test_Crash crash;
  bool crash_to_system;
} Options;

typedef enum Options_Result {
  OPTIONS_START,
  OPTIONS_HELP,
  OPTIONS_WRONG,
} Options_Result;

[[nodiscard]] Options options_default(void);
[[nodiscard]] Options_Result options_parse(Options *options, int count, char *arguments[]);
void options_print_help(void);
