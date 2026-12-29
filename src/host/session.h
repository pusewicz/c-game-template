#pragma once

#include "base/types.h"
#include "host/user_data.h"

enum {
  SESSION_FORMAT = 1,
  SESSION_SIZE_LIMIT = 16 * 1024 * 1024,
  SESSION_HASH_TICKS = TICKS_PER_SECOND,
  SESSIONS_KEPT = 5,
  SESSION_NAME_SIZE = 64,
};

constexpr char SESSION_MAGIC[4] = {'R', 'P', 'L', 'Y'};

typedef struct {
  char magic[4];
  u32 format;
  char version[32];
  char commit[48];
  u64 layout;
  u64 seed;
  u32 save_version;
  u32 save_size;
} Session_Header;

typedef enum Session_Entry_Kind : u32 {
  SESSION_INPUT = 1,
  SESSION_HASH = 2,
  SESSION_RELOAD = 3,
  SESSION_END = 4,
} Session_Entry_Kind;

typedef struct {
  u32 tick;
  u32 kind;
  Vec2 move;
  u32 held;
  u32 pressed;
  u64 hash;
} Session_Entry;

static_assert(sizeof(Session_Header) == 112);
static_assert(sizeof(Session_Entry) == 32);

typedef struct {
  SDL_IOStream *file;
  u32 tick;
  usize size;
  Input input;
} Session;

[[nodiscard]] u64 session_layout(Module const *m);
[[nodiscard]] u32 session_checksum(Session_Header const *header, Bytes save);
[[nodiscard]] bool session_open(Session *session, char const *directory, Module const *m,
                                Loaded_Save save, char name[SESSION_NAME_SIZE]);
void session_input(Session *session, Input input);
void session_hash(Session *session, Module const *m);
void session_close(Session *session, Session_Entry_Kind kind);
