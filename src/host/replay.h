#pragma once

#include "base/types.h"
#include "host/session.h"

typedef enum ReplayEnd {
  REPLAY_RUNNING,
  REPLAY_COMPLETE,
  REPLAY_CUT,
  REPLAY_RELOADED,
  REPLAY_DIFFERENT,
} ReplayEnd;

typedef struct {
  bool loaded;
  SessionHeader header;
  u8 *save;
  usize entry_count;
  SessionEntry *entries COUNTED_BY(entry_count);
  usize index;
  u32 tick;
  Input input;
  u32 equal_tick;
  int checks;
  ReplayEnd end;
  bool reported;
} Replay;

[[nodiscard]] bool replay_load(Replay *replay, char const *path);
[[nodiscard]] bool replay_parse(Replay *replay, Bytes file);
void replay_destroy(Replay *replay);
[[nodiscard]] bool replay_fits(Replay const *replay, Module const *m);
[[nodiscard]] bool replay_begin(Replay const *replay, Module *m);
[[nodiscard]] bool replay_input(Replay *replay, Input *input);
void replay_hash(Replay *replay, Module const *m);
[[nodiscard]] bool replay_report(Replay *replay);
