#include "engine/diagnostics/log.h"

#include <stdio.h>

#include "engine/diagnostics/files.h"

static char const LOG_NAME[] = "log";

void diagnostics_path(char path[PATH_SIZE], char const *directory, char const *name, int number) {
  int length;
  if (number == 0) {
    length = SDL_snprintf(path, PATH_SIZE, "%s/%s.txt", directory, name);
  } else {
    length = SDL_snprintf(path, PATH_SIZE, "%s/%s.%d.txt", directory, name, number);
  }
  GUARD(length > 0 && length < PATH_SIZE);
}

void diagnostics_rotate(char const *directory, char const *name) {
  for (int number = LOG_KEPT_FILES - 1; number >= 0; number--) {
    char source[PATH_SIZE];
    diagnostics_path(source, directory, name, number);
    if (!file_exists(source)) {
      continue;
    }
    char target[PATH_SIZE];
    diagnostics_path(target, directory, name, number + 1);
    if (!SDL_RenamePath(source, target)) {
      SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot rename an old file");
    }
  }
}

static char const *level_name(SDL_LogPriority priority) {
  if (priority >= SDL_LOG_PRIORITY_CRITICAL) {
    return "FATAL";
  }
  if (priority >= SDL_LOG_PRIORITY_ERROR) {
    return "ERROR";
  }
  return priority >= SDL_LOG_PRIORITY_WARN ? "WARN" : "INFO";
}

static void write_file(Log_File *log, char const *level, char const *message) {
  if (log->size >= LOG_SIZE_LIMIT) {
    return;
  }
  SDL_Time now = 0;
  SDL_DateTime time = {};
  SDL_GetCurrentTime(&now);
  SDL_TimeToDateTime(now, &time, false);
  char line[2048];
  SDL_snprintf(line, sizeof line, "%02d:%02d:%02d %s %s", time.hour, time.minute, time.second,
               level, message);
  log->size += SDL_strlen(line) + 1;
  char const *text = log->size >= LOG_SIZE_LIMIT ? "The log is full" : line;
  SDL_WriteIO(log->file, text, SDL_strlen(text));
  SDL_WriteIO(log->file, "\n", 1);
}

static void SDLCALL write_log(void *user_data, int category, SDL_LogPriority priority,
                              char const *message) {
  (void)category;
  char const *level = level_name(priority);
  (void)fprintf(stderr, "[%s] %s\n", level, message);
  if (user_data != nullptr) {
    write_file(user_data, level, message);
  }
}

void log_to_console(void) {
  SDL_SetLogOutputFunction(write_log, nullptr);
}

bool log_open(Log_File *log, char const *directory) {
  diagnostics_rotate(directory, LOG_NAME);
  char path[PATH_SIZE];
  diagnostics_path(path, directory, LOG_NAME, 0);
  *log = (Log_File){.file = file_create_unbuffered(path)};
  if (log->file == nullptr) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the log file");
    return false;
  }
  SDL_SetLogOutputFunction(write_log, log);
  return true;
}

void log_close(Log_File *log) {
  if (log->file != nullptr) {
    log_to_console();
    SDL_CloseIO(log->file);
  }
  *log = (Log_File){};
}
