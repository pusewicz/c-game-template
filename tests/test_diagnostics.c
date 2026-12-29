#include "base/types.h"
#include "engine/diagnostics/crash.h"
#include "engine/diagnostics/crash_internal.h"
#include "engine/diagnostics/files.h"
#include "engine/diagnostics/log.h"
#include "test_files.h"

static void test_old_logs_have_a_limit_in_number(void) {
  Test_Folder const folder = folder_create("log");
  for (int run = 0; run < LOG_KEPT_FILES + 3; run++) {
    Log_File log;
    GUARD(log_open(&log, folder.path));
    SDL_Log("Run %d", run);
    log_close(&log);
  }
  char path[PATH_SIZE];
  diagnostics_path(path, folder.path, "log", LOG_KEPT_FILES);
  Bytes const oldest = load_bytes(path);
  GUARD(oldest.count > 6);
  GUARD(SDL_memcmp(oldest.data + oldest.count - 6, "Run 2\n", 6) == 0);
  free_bytes(oldest);
  diagnostics_path(path, folder.path, "log", LOG_KEPT_FILES + 1);
  GUARD(!file_exists(path));
  folder_remove(&folder);
}

static void test_a_log_has_a_limit_in_size(void) {
  Test_Folder const folder = folder_create("log");
  Log_File log = {.file = nullptr};
  GUARD(log_open(&log, folder.path));
  log.size = LOG_SIZE_LIMIT - 1000;
  usize const start = log.size;
  for (int line = 0; line < 100; line++) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "A line that is long enough to fill the log");
  }
  GUARD(log.size > start);
  log_close(&log);
  char path[PATH_SIZE];
  diagnostics_path(path, folder.path, "log", 0);
  Bytes const text = load_bytes(path);
  GUARD(text.count > 500 && text.count <= 1100);
  GUARD(SDL_memcmp(text.data + text.count - 16, "The log is full\n", 16) == 0);
  free_bytes(text);
  folder_remove(&folder);
}

static void test_only_a_test_crash_ends_without_the_system(void) {
  crash_test(CRASH_NONE, false);
  GUARD(!crash_exits_after_report());
}

static void test_a_fact_replaces_the_one_with_the_same_name(void) {
  crash_set_fact("One", "first");
  crash_set_fact("Two", "second");
  crash_set_fact("One", "third");
  GUARD(crash_fact_count() == 2);
  GUARD(SDL_strcmp(crash_fact(0)->value, "third") == 0);
}

int main(void) {
  log_to_console();
  test_old_logs_have_a_limit_in_number();
  test_a_log_has_a_limit_in_size();
  test_only_a_test_crash_ends_without_the_system();
  test_a_fact_replaces_the_one_with_the_same_name();
  return 0;
}
