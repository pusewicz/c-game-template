#include "host/replay.h"

#include "base/types.h"
#include "engine/cleanup.h"
#include "game_info.h"

bool replay_load(Replay *replay, char const *path) {
  usize size = 0;
  FREE_LATER void *data = SDL_LoadFile(path, &size);
  if (data == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot read the replay file");
    return false;
  }
  bool const parsed = replay_parse(replay, (Bytes){.count = size, .data = data});
  if (!parsed) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The file is not a replay of this format, or its start is damaged");
  }
  return parsed;
}

void replay_destroy(Replay *replay) {
  SDL_free(replay->save);
  SDL_free(replay->entries);
  *replay = (Replay){};
}

[[nodiscard]] static bool take(Bytes *rest, void *target, usize size) {
  if (rest->count < size) {
    return false;
  }
  if (size > 0) {
    SDL_memcpy(target, rest->data, size);
  }
  *rest = slice_from(*rest, size);
  return true;
}

static usize good_entries(usize count, Session_Entry const entries[]) {
  u32 tick = 0;
  for (usize index = 0; index < count; index++) {
    Session_Entry const *entry = &entries[index];
    if (entry->kind < SESSION_INPUT || entry->kind > SESSION_END || entry->tick < tick) {
      return index;
    }
    tick = entry->tick;
  }
  return count;
}

[[nodiscard]] static bool parse_start(Replay *replay, Bytes *rest) {
  Session_Header *header = &replay->header;
  if (!take(rest, header, sizeof *header) ||
      SDL_memcmp(header->magic, SESSION_MAGIC, sizeof header->magic) != 0 ||
      header->format != SESSION_FORMAT || header->save_size > rest->count) {
    return false;
  }
  header->version[sizeof header->version - 1] = '\0';
  header->commit[sizeof header->commit - 1] = '\0';
  replay->save = SDL_malloc(header->save_size);
  GUARD(replay->save != nullptr);
  u32 checksum = 0;
  Bytes const save = {.count = header->save_size, .data = replay->save};
  return take(rest, replay->save, header->save_size) && take(rest, &checksum, sizeof checksum) &&
         checksum == session_checksum(header, save);
}

bool replay_parse(Replay *replay, Bytes file) {
  *replay = (Replay){};
  Bytes rest = file;
  if (!parse_start(replay, &rest)) {
    replay_destroy(replay);
    return false;
  }
  usize const count = rest.count / sizeof(Session_Entry);
  Session_Entry *entries = SDL_calloc(count, sizeof *entries);
  GUARD(entries != nullptr);
  bool const copied = take(&rest, entries, count * sizeof *entries);
  GUARD(copied);
  replay->entry_count = good_entries(count, entries);
  replay->entries = entries;
  replay->loaded = true;
  return true;
}

bool replay_fits(Replay const *replay, Module const *m) {
  Session_Header const *header = &replay->header;
  if (SDL_strcmp(header->version, GAME_VERSION) != 0 ||
      SDL_strcmp(header->commit, GAME_COMMIT) != 0) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The replay is from version %s, commit %s. This game is version %s, commit %s. The "
                "result can be different",
                header->version, header->commit, GAME_VERSION, GAME_COMMIT);
    return false;
  }
  if (header->layout != session_layout(m)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The types of the rules changed after the replay. The result can be different");
    return false;
  }
  if (SDL_strcmp(header->commit, "none") == 0 || SDL_strstr(header->commit, "-dirty") != nullptr) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The commit %s does not identify the rules. The result can be different",
                header->commit);
  }
  return true;
}

bool replay_begin(Replay const *replay, Module *m) {
  (void)replay_fits(replay, m);
  u32 const version = replay->header.save_version;
  Bytes const save = {.count = replay->header.save_size, .data = replay->save};
  if (version != 0 && !m->api.game_load(m->game, version, save)) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The game cannot use the save of version %u in the replay", version);
    return false;
  }
  return true;
}

static u64 cut_tick(Replay const *replay) {
  if (replay->entry_count == 0) {
    return 0;
  }
  u64 const last = replay->entries[replay->entry_count - 1].tick;
  return (last / SESSION_HASH_TICKS + 1) * SESSION_HASH_TICKS;
}

static void take_entry(Replay *replay, Session_Entry const *entry) {
  switch ((Session_Entry_Kind)entry->kind) {
  case SESSION_INPUT:
    replay->input = (Input){.move = entry->move, .held = entry->held, .pressed = entry->pressed};
    break;
  case SESSION_HASH:
    break;
  case SESSION_RELOAD:
    replay->end = REPLAY_RELOADED;
    break;
  case SESSION_END:
    replay->end = REPLAY_COMPLETE;
    break;
  }
}

bool replay_input(Replay *replay, Input *input) {
  while (replay->end == REPLAY_RUNNING && replay->index < replay->entry_count &&
         replay->entries[replay->index].tick == replay->tick) {
    take_entry(replay, &replay->entries[replay->index]);
    replay->index += 1;
  }
  if (replay->end == REPLAY_RUNNING && replay->index == replay->entry_count &&
      replay->tick >= cut_tick(replay)) {
    replay->end = REPLAY_CUT;
  }
  if (replay->end != REPLAY_RUNNING) {
    return false;
  }
  replay->tick += 1;
  *input = replay->input;
  return true;
}

void replay_hash(Replay *replay, Module const *m) {
  if (replay->index >= replay->entry_count) {
    return;
  }
  Session_Entry const *entry = &replay->entries[replay->index];
  if (entry->kind != SESSION_HASH || entry->tick != replay->tick) {
    return;
  }
  replay->index += 1;
  if (entry->hash != module_status(m).hash) {
    replay->end = REPLAY_DIFFERENT;
    return;
  }
  replay->checks += 1;
  replay->equal_tick = replay->tick;
}

static void write_report(Replay const *replay) {
  switch (replay->end) {
  case REPLAY_RUNNING:
    SDL_Log("The replay stopped before its end, at tick %u", replay->tick);
    break;
  case REPLAY_COMPLETE:
    SDL_Log("The replay is complete, at tick %u", replay->tick);
    break;
  case REPLAY_CUT:
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The replay file has no end. The last ticks are a guess, up to tick %u",
                replay->tick);
    break;
  case REPLAY_RELOADED:
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The code was reloaded at tick %u. The replay is not valid after it", replay->tick);
    break;
  case REPLAY_DIFFERENT:
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The replay is different at tick %u. It was equal at tick %u", replay->tick,
                 replay->equal_tick);
    break;
  }
  SDL_Log("%d state hashes are equal", replay->checks);
}

bool replay_report(Replay *replay) {
  if (!replay->reported) {
    replay->reported = true;
    write_report(replay);
  }
  return replay->end != REPLAY_DIFFERENT;
}
