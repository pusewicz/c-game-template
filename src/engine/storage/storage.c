#include "engine/storage/storage.h"

#include "base/types.h"
#include "engine/cleanup.h"

#include <stdio.h>

static constexpr char MAGIC[4] = {'S', 'A', 'V', 'E'};

typedef struct {
  char magic[4];
  u32 version;
  u32 size;
  u32 checksum;
} Header;

static_assert(sizeof(Header) == 16);
static_assert(SDL_BYTEORDER == SDL_LIL_ENDIAN);

bool file_exists(char const *path) {
  return SDL_GetPathInfo(path, nullptr);
}

void path_join(char path[PATH_SIZE], char const *directory, char const *name) {
  int const length = SDL_snprintf(path, PATH_SIZE, "%s/%s", directory, name);
  GUARD(length > 0 && length < PATH_SIZE);
}

static void add_suffix(char result[PATH_SIZE], char const *path, char const *suffix) {
  int const length = SDL_snprintf(result, PATH_SIZE, "%s%s", path, suffix);
  GUARD(length > 0 && length < PATH_SIZE);
}

void storage_backup_path(char backup[PATH_SIZE], char const *path) {
  add_suffix(backup, path, ".backup");
}

bool file_read(Arena *arena, char const *path, Bytes *data) {
  CLOSE_LATER SDL_IOStream *file = SDL_IOFromFile(path, "rb");
  if (file == nullptr) {
    return false;
  }
  i64 const size = SDL_GetIOSize(file);
  u8 *bytes = size >= 0 ? arena_push(arena, (usize)size) : nullptr;
  bool const complete = bytes != nullptr && SDL_ReadIO(file, bytes, (usize)size) == (usize)size;
  if (complete) {
    *data = (Bytes){.count = (usize)size, .data = bytes};
  }
  return complete;
}

SDL_IOStream *file_create_unbuffered(char const *path) {
  SDL_IOStream *file = SDL_IOFromFile(path, "wb");
  if (file != nullptr) {
    FILE *stream = SDL_GetPointerProperty(SDL_GetIOProperties(file),
                                          SDL_PROP_IOSTREAM_STDIO_FILE_POINTER, nullptr);
    if (stream != nullptr) {
      (void)setvbuf(stream, nullptr, _IONBF, 0);
    }
  }
  return file;
}

bool file_write(char const *path, Bytes data) {
  SDL_IOStream *file = SDL_IOFromFile(path, "wb");
  if (file == nullptr) {
    return false;
  }
  bool const written = SDL_WriteIO(file, data.data, data.count) == data.count;
  bool const flushed = SDL_FlushIO(file);
  bool const closed = SDL_CloseIO(file);
  return written && flushed && closed;
}

bool file_replace(char const *path, Bytes data, bool keep_backup) {
  char staged[PATH_SIZE];
  add_suffix(staged, path, ".new");
  if (!file_write(staged, data)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot write a file");
    SDL_RemovePath(staged);
    return false;
  }
  if (keep_backup) {
    char backup[PATH_SIZE];
    storage_backup_path(backup, path);
    if (!SDL_RenamePath(path, backup)) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot keep the backup");
      return false;
    }
  }
  if (!SDL_RenamePath(staged, path)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot replace a file");
    return false;
  }
  return true;
}

static u32 checksum(u32 version, Bytes data) {
  return SDL_crc32(SDL_crc32(0, &version, sizeof version), data.data, data.count);
}

Stored storage_parse(Bytes file) {
  Header header;
  if (file.count < sizeof header) {
    return (Stored){.status = STORAGE_DAMAGED};
  }
  SDL_memcpy(&header, file.data, sizeof header);
  Bytes const data = slice_from(file, sizeof header);
  if (SDL_memcmp(header.magic, MAGIC, sizeof MAGIC) != 0 || header.size != data.count ||
      data.count > STORAGE_SIZE_LIMIT || header.checksum != checksum(header.version, data)) {
    return (Stored){.status = STORAGE_DAMAGED};
  }
  return (Stored){.status = STORAGE_LOADED, .version = header.version, .data = data};
}

static Stored read_stored(Arena *arena, char const *path) {
  if (!file_exists(path)) {
    return (Stored){.status = STORAGE_MISSING};
  }
  Bytes file;
  if (!file_read(arena, path, &file)) {
    return (Stored){.status = STORAGE_DAMAGED};
  }
  return storage_parse(file);
}

bool storage_store(Arena *arena, char const *path, u32 version, Bytes data) {
  char backup_path[PATH_SIZE];
  storage_backup_path(backup_path, path);
  Stored const main = read_stored(arena, path);
  Stored const backup = read_stored(arena, backup_path);
  bool const main_is_good = main.status == STORAGE_LOADED;
  bool const backup_is_newer = backup.status == STORAGE_LOADED && backup.version > version;
  if (main_is_good ? main.version > version : backup_is_newer) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The save or its backup has a newer version. Both stay as they are");
    return false;
  }
  u8 *bytes = arena_push(arena, sizeof(Header) + data.count);
  if (bytes == nullptr || data.count > STORAGE_SIZE_LIMIT) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The save is too large");
    return false;
  }
  Header header = {
      .version = version, .size = (u32)data.count, .checksum = checksum(version, data)};
  SDL_memcpy(header.magic, MAGIC, sizeof MAGIC);
  SDL_memcpy(bytes, &header, sizeof header);
  SDL_memcpy(&bytes[sizeof header], data.data, data.count);
  Bytes const file = {.count = sizeof header + data.count, .data = bytes};
  return file_replace(path, file, main_is_good && !backup_is_newer);
}

Stored storage_load(Arena *arena, char const *path, u32 newest_version) {
  Stored stored = read_stored(arena, path);
  if (stored.status != STORAGE_LOADED) {
    Storage_Status const main_status = stored.status;
    char backup_path[PATH_SIZE];
    storage_backup_path(backup_path, path);
    stored = read_stored(arena, backup_path);
    if (stored.status != STORAGE_LOADED) {
      return (Stored){.status = main_status != STORAGE_MISSING ? main_status : stored.status};
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The save is %s. The game uses the backup",
                main_status == STORAGE_MISSING ? "missing" : "damaged");
    stored.status = STORAGE_LOADED_BACKUP;
  }
  if (stored.version > newest_version) {
    return (Stored){.status = STORAGE_NEWER, .version = stored.version};
  }
  return stored;
}
