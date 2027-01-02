#pragma once

#include "base/types.h"
#include "engine/diagnostics/crash.h"

enum {
  CRASH_FACT_LIMIT = 16,
  CRASH_MODULE_SIZE = 1024
};

typedef struct {
  char name[32];
  char value[CRASH_FACT_TEXT_SIZE];
} Crash_Fact;

typedef struct {
  char module[CRASH_MODULE_SIZE];
  uptr base;
  char const *procedure;
} Address_Owner;

[[nodiscard]] int crash_fact_count(void);
[[nodiscard]] Crash_Fact const *crash_fact(int index);
[[nodiscard]] bool crash_exits_after_report(void);
void crash_write(char const *message, void *fault);

void crash_install_handlers(void);
int crash_capture_stack(int limit, uptr frames[], void *fault);
[[nodiscard]] usize crash_system_stack(usize size, char text[]);
void crash_address_owner(uptr address, Address_Owner *owner);
void crash_write_report(char const *path, usize size, char const text[]);
[[noreturn]] void crash_exit(int code);
