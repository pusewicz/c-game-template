#include "host/session.h"

#include "base/hash.h"
#include "base/types.h"
#include "game_info.h"
#include "layouts.h"

#define SESSION_PATTERN "replay-*.dat"

static_assert(sizeof GAME_VERSION <= sizeof((Session_Header){}.version));
static_assert(sizeof GAME_COMMIT <= sizeof((Session_Header){}.commit));

u64 session_layout(Module const *m) {
  u64 hash = hash_number(HASH_SEED, m->api.game.layout);
  hash = hash_number(hash, m->api.save.layout);
  return hash_number(hash, LAYOUT_INPUT);
}

u32 session_checksum(Session_Header const *header, Bytes save) {
  return SDL_crc32(SDL_crc32(0, header, sizeof *header), save.data, save.count);
}

static void write_bytes(Session *session, void const *data, usize size) {
  if (session->file == nullptr) {
    return;
  }
  if (SDL_WriteIO(session->file, data, size) != size) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot write the replay file");
    SDL_CloseIO(session->file);
    session->file = nullptr;
    return;
  }
  session->size += size;
}

static void session_path(char const *directory, char path[PATH_SIZE],
                         char name[SESSION_NAME_SIZE]) {
  SDL_Time now = 0;
  SDL_DateTime time = {};
  SDL_GetCurrentTime(&now);
  SDL_TimeToDateTime(now, &time, false);
  for (int number = 0;; number++) {
    SDL_snprintf(name, SESSION_NAME_SIZE, "replay-%04d%02d%02d-%02d%02d%02d-%d.dat", time.year,
                 time.month, time.day, time.hour, time.minute, time.second, number);
    path_join(path, directory, name);
    if (!file_exists(path)) {
      return;
    }
  }
}

static int SDLCALL compare_names(void const *a, void const *b) {
  char const *const *first = a;
  char const *const *second = b;
  return SDL_strcmp(*first, *second);
}

static void remove_old_sessions(char const *directory) {
  int count = 0;
  char **names = SDL_GlobDirectory(directory, SESSION_PATTERN, 0, &count);
  if (names == nullptr) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot read the folder of the replay files");
    return;
  }
  SDL_qsort(names, (usize)count, sizeof *names, compare_names);
  for (int index = 0; index < count - SESSIONS_KEPT + 1; index++) {
    char path[PATH_SIZE];
    path_join(path, directory, names[index]);
    if (!SDL_RemovePath(path)) {
      SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot remove an old replay file");
    }
  }
  SDL_free(names);
}

bool session_open(Session *session, char const *directory, Module const *m, Loaded_Save save,
                  char name[SESSION_NAME_SIZE]) {
  remove_old_sessions(directory);
  char path[PATH_SIZE];
  session_path(directory, path, name);
  *session = (Session){.file = file_create_unbuffered(path)};
  if (session->file == nullptr) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the replay file");
    return false;
  }
  Session_Header header = {
      .format = SESSION_FORMAT,
      .version = GAME_VERSION,
      .commit = GAME_COMMIT,
      .layout = session_layout(m),
      .seed = m->seed,
      .save_version = save.version,
      .save_size = (u32)save.bytes.count,
  };
  SDL_memcpy(header.magic, SESSION_MAGIC, sizeof header.magic);
  u32 const checksum = session_checksum(&header, save.bytes);
  write_bytes(session, &header, sizeof header);
  if (save.bytes.count > 0) {
    write_bytes(session, save.bytes.data, save.bytes.count);
  }
  write_bytes(session, &checksum, sizeof checksum);
  return session->file != nullptr;
}

static void write_entry(Session *session, Session_Entry entry) {
  if (session->size + 2 * sizeof entry > SESSION_SIZE_LIMIT) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The replay file is full. The rest of this session is not in it");
    session_close(session, SESSION_END);
    return;
  }
  entry.tick = session->tick;
  write_bytes(session, &entry, sizeof entry);
}

void session_input(Session *session, Input input) {
  if (session->file == nullptr) {
    return;
  }
  if (session->tick == 0 || !input_equal(session->input, input)) {
    write_entry(session, (Session_Entry){.kind = SESSION_INPUT,
                                         .move = input.move,
                                         .held = input.held,
                                         .pressed = input.pressed});
    session->input = input;
  }
  session->tick += 1;
}

void session_hash(Session *session, Module const *m) {
  if (session->file == nullptr || session->tick % SESSION_HASH_TICKS != 0) {
    return;
  }
  write_entry(session, (Session_Entry){.kind = SESSION_HASH, .hash = module_status(m).hash});
}

void session_close(Session *session, Session_Entry_Kind kind) {
  if (session->file == nullptr) {
    return;
  }
  Session_Entry const entry = {.tick = session->tick, .kind = kind};
  write_bytes(session, &entry, sizeof entry);
  if (session->file != nullptr) {
    SDL_CloseIO(session->file);
    session->file = nullptr;
  }
}
