#include "engine/diagnostics/crash.h"

#include <SDL3/SDL.h>
#include <stdatomic.h>

#include "base/types.h"
#include "engine/diagnostics/crash_internal.h"
#include "engine/diagnostics/files.h"

enum {
  STACK_DEPTH = 48,
  REPORT_SIZE = 16 * 1024,
  STACK_BLOCK = 4096
};

static char const CRASH_NAME[] = "crash";

typedef struct {
  char path[PATH_SIZE];
  int fact_count;
  Crash_Fact facts[CRASH_FACT_LIMIT];
  char report[REPORT_SIZE];
  usize report_size;
  atomic_bool written;
  bool exit_after_report;
} Crash_State;

static Crash_State state;

int crash_fact_count(void) {
  return state.fact_count;
}

Crash_Fact const *crash_fact(int index) {
  GUARD(index >= 0 && index < state.fact_count);
  return &state.facts[index];
}

bool crash_exits_after_report(void) {
  return state.exit_after_report;
}

void crash_rotate(char const *directory) {
  char path[PATH_SIZE];
  diagnostics_path(path, directory, CRASH_NAME, 0);
  if (file_exists(path)) {
    diagnostics_rotate(directory, CRASH_NAME);
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The last run crashed. The report is %s.1.txt in the folder of this log",
                CRASH_NAME);
  }
}

void crash_install(char const *directory) {
  diagnostics_path(state.path, directory, CRASH_NAME, 0);
  uptr frames[4];
  (void)crash_capture_stack(4, frames, nullptr);
#if !__has_feature(address_sanitizer) && !__has_feature(thread_sanitizer)
  crash_install_handlers();
#endif
}

void crash_set_fact(char const *name, char const *value) {
  Crash_Fact *fact = nullptr;
  for (int index = 0; index < state.fact_count; index++) {
    if (SDL_strcmp(state.facts[index].name, name) == 0) {
      fact = &state.facts[index];
    }
  }
  if (fact == nullptr) {
    GUARD(state.fact_count < CRASH_FACT_LIMIT);
    fact = &state.facts[state.fact_count];
    state.fact_count += 1;
    SDL_strlcpy(fact->name, name, sizeof fact->name);
  }
  SDL_utf8strlcpy(fact->value, value, sizeof fact->value);
}

static char const *base_name(char const *path) {
  usize start = 0;
  for (usize index = 0; path[index] != '\0'; index++) {
    if (path[index] == '/' || path[index] == '\\') {
      start = index + 1;
    }
  }
  return &path[start];
}

[[gnu::format(printf, 1, 2)]]
static void add_line(char const *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  usize const left = REPORT_SIZE - state.report_size;
  int const length = SDL_vsnprintf(&state.report[state.report_size], left, format, arguments);
  va_end(arguments);
  if (length > 0) {
    usize const added = (usize)length;
    state.report_size += added < left ? added : left - 1;
  }
}

void crash_write(char const *message, void *fault) {
  if (state.path[0] == '\0' || atomic_exchange(&state.written, true)) {
    return;
  }
  uptr frames[STACK_DEPTH];
  int const count = crash_capture_stack(STACK_DEPTH, frames, fault);
  add_line("%s\n\n", message);
  for (int index = 0; index < state.fact_count; index++) {
    add_line("%s: %s\n", state.facts[index].name, state.facts[index].value);
  }
  add_line("\n");
  for (int depth = 0; depth < count; depth++) {
    uptr const address = depth == 0 || frames[depth] == 0 ? frames[depth] : frames[depth] - 1;
    Address_Owner owner;
    crash_address_owner(address, &owner);
    add_line("%s+0x%" SDL_PRIx64 " %s\n", base_name(owner.module), (u64)(address - owner.base),
             owner.procedure);
  }
  state.report_size +=
      crash_system_stack(REPORT_SIZE - state.report_size, &state.report[state.report_size]);
  crash_write_report(state.path, state.report_size, state.report);
  if (state.exit_after_report) {
    crash_exit(CRASH_TEST_EXIT_CODE);
  }
}

void crash_guard(char const *file, int line, char const *message) {
  char text[1024];
  SDL_snprintf(text, sizeof text, "GUARD failed: %s (%s:%d)", message, base_name(file), line);
  crash_write(text, nullptr);
}

[[gnu::noinline]]
static int use_stack(int depth, int limit) {
  int volatile memory[STACK_BLOCK] = {};
  memory[depth % STACK_BLOCK] = depth;
  if (depth == limit) {
    return depth;
  }
  return use_stack(depth + 1, limit) ^ memory[(depth * 7LL) % STACK_BLOCK];
}

void crash_test(Test_Crash kind, bool to_system) {
  state.exit_after_report = kind != CRASH_NONE && !to_system;
  int volatile values[3] = {1, 2, 3};
  int volatile limit = -1;
  switch (kind) {
  case CRASH_NONE:
    break;
  case CRASH_ASSERTION:
    guard_failed(__FILE__, __LINE__, "This is a test crash");
  case CRASH_BOUNDS:
    limit = values[3 + state.fact_count];
    break;
  case CRASH_MEMORY:
    *(int volatile *)(uptr)((usize)state.fact_count * sizeof(int)) = 1;
    break;
  case CRASH_STACK:
    limit = use_stack(0, limit);
    break;
  }
}
