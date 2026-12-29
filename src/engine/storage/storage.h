#pragma once

#include <SDL3/SDL.h>

#include "base/arena.h"
#include "base/bytes.h"
#include "base/types.h"

enum {
  PATH_SIZE = 4096,
  STORAGE_SIZE_LIMIT = 16 * 1024 * 1024
};

typedef enum Storage_Status {
  STORAGE_MISSING,
  STORAGE_LOADED,
  STORAGE_LOADED_BACKUP,
  STORAGE_DAMAGED,
  STORAGE_NEWER,
} Storage_Status;

typedef struct {
  Storage_Status status;
  u32 version;
  Bytes data;
} Stored;

[[nodiscard]] bool file_exists(char const *path);
[[nodiscard]] bool file_read(Arena *arena, char const *path, Bytes *data);
[[nodiscard]] SDL_IOStream *file_create_unbuffered(char const *path);
[[nodiscard]] bool file_write(char const *path, Bytes data);
[[nodiscard]] bool file_replace(char const *path, Bytes data, bool keep_backup);
void path_join(char path[PATH_SIZE], char const *directory, char const *name);

void storage_backup_path(char backup[PATH_SIZE], char const *path);
[[nodiscard]] Stored storage_parse(Bytes file);
[[nodiscard]] Stored storage_load(Arena *arena, char const *path, u32 newest_version);
[[nodiscard]] bool storage_store(Arena *arena, char const *path, u32 version, Bytes data);
