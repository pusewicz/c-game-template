#include "base/types.h"
#include "test_files.h"

typedef struct {
  Test_Folder folder;
  char path[PATH_SIZE];
  char backup[PATH_SIZE];
} Files;

static alignas(ARENA_ALIGN) unsigned char memory[4096];

static Files files_create(void) {
  Files files = {.folder = folder_create("storage")};
  path_join(files.path, files.folder.path, "save");
  storage_backup_path(files.backup, files.path);
  return files;
}

static bool store(char const *path, u32 version, u8 value) {
  Arena arena = arena_make(memory, sizeof memory);
  bool const stored = storage_store(&arena, path, version, (Bytes){.count = 1, .data = &value});
  arena_release(&arena);
  return stored;
}

static void expect_load(char const *path, Storage_Status status, u8 first) {
  Arena arena = arena_make(memory, sizeof memory);
  Stored const stored = storage_load(&arena, path, 2);
  GUARD(stored.status == status);
  if (status == STORAGE_LOADED || status == STORAGE_LOADED_BACKUP) {
    GUARD(stored.data.count == 1 && stored.data.data[0] == first);
  } else {
    GUARD(stored.data.count == 0);
  }
  arena_release(&arena);
}

static void damage(char const *path) {
  usize size = 0;
  u8 *bytes = SDL_LoadFile(path, &size);
  GUARD(bytes != nullptr && size > 0);
  bytes[size - 1] ^= 1;
  GUARD(SDL_SaveFile(path, bytes, size));
  SDL_free(bytes);
}

static void expect_same(char const *path, Bytes before) {
  Bytes const after = load_bytes(path);
  GUARD(after.count == before.count);
  GUARD(SDL_memcmp(after.data, before.data, after.count) == 0);
  free_bytes(after);
}

static void test_a_save_comes_back_with_its_version(void) {
  Files const files = files_create();
  expect_load(files.path, STORAGE_MISSING, 0);
  GUARD(store(files.path, 1, 5));
  Arena arena = arena_make(memory, sizeof memory);
  Stored const stored = storage_load(&arena, files.path, 2);
  GUARD(stored.status == STORAGE_LOADED && stored.version == 1);
  GUARD(stored.data.count == 1 && stored.data.data[0] == 5);
  arena_release(&arena);
  GUARD(!file_exists(files.backup));
  folder_remove(&files.folder);
}

static void test_a_damaged_save_uses_the_backup_and_never_replaces_it(void) {
  Files const files = files_create();
  GUARD(store(files.path, 2, 1));
  GUARD(store(files.path, 2, 2));
  expect_load(files.path, STORAGE_LOADED, 2);
  damage(files.path);
  expect_load(files.path, STORAGE_LOADED_BACKUP, 1);
  GUARD(store(files.path, 2, 3));
  expect_load(files.path, STORAGE_LOADED, 3);
  damage(files.path);
  expect_load(files.path, STORAGE_LOADED_BACKUP, 1);
  GUARD(SDL_RemovePath(files.path));
  expect_load(files.path, STORAGE_LOADED_BACKUP, 1);
  damage(files.backup);
  expect_load(files.path, STORAGE_DAMAGED, 0);
  folder_remove(&files.folder);
}

static void test_a_newer_backup_stays_when_the_main_file_is_damaged_or_missing(void) {
  Files const files = files_create();
  GUARD(store(files.path, 3, 8));
  GUARD(store(files.path, 3, 9));
  damage(files.path);
  Bytes const main = load_bytes(files.path);
  Bytes const backup = load_bytes(files.backup);
  expect_load(files.path, STORAGE_NEWER, 0);
  GUARD(!store(files.path, 2, 1));
  expect_same(files.path, main);
  expect_same(files.backup, backup);
  GUARD(SDL_RemovePath(files.path));
  expect_load(files.path, STORAGE_NEWER, 0);
  GUARD(!store(files.path, 2, 1));
  GUARD(!file_exists(files.path));
  expect_same(files.backup, backup);
  free_bytes(main);
  free_bytes(backup);
  folder_remove(&files.folder);
}

static void test_an_older_main_file_is_replaced_and_its_newer_backup_stays(void) {
  Files const files = files_create();
  GUARD(store(files.path, 2, 4));
  GUARD(store(files.backup, 3, 8));
  Bytes const backup = load_bytes(files.backup);
  GUARD(store(files.path, 2, 5));
  expect_load(files.path, STORAGE_LOADED, 5);
  expect_same(files.backup, backup);
  free_bytes(backup);
  folder_remove(&files.folder);
}

static void test_a_newer_save_stays_as_it_is(void) {
  Files const files = files_create();
  GUARD(store(files.path, 3, 9));
  Bytes const before = load_bytes(files.path);
  expect_load(files.path, STORAGE_NEWER, 0);
  GUARD(!store(files.path, 2, 1));
  expect_same(files.path, before);
  free_bytes(before);
  folder_remove(&files.folder);
}

int main(void) {
  test_a_save_comes_back_with_its_version();
  test_a_damaged_save_uses_the_backup_and_never_replaces_it();
  test_a_newer_backup_stays_when_the_main_file_is_damaged_or_missing();
  test_an_older_main_file_is_replaced_and_its_newer_backup_stays();
  test_a_newer_save_stays_as_it_is();
  return 0;
}
