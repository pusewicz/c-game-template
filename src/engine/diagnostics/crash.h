#pragma once

typedef enum Test_Crash {
  CRASH_NONE,
  CRASH_ASSERTION,
  CRASH_BOUNDS,
  CRASH_MEMORY,
  CRASH_STACK,
} Test_Crash;

enum {
  CRASH_TEST_EXIT_CODE = 86,
  CRASH_FACT_TEXT_SIZE = 240
};

void crash_rotate(char const *directory);
void crash_install(char const *directory);
void crash_set_fact(char const *name, char const *value);
void crash_guard(char const *file, int line, char const *message);
void crash_test(Test_Crash kind, bool to_system);
