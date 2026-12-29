#include "host/replay.h"

int LLVMFuzzerTestOneInput(u8 const *data, usize size);

static void parse(Bytes file) {
  Replay replay;
  if (!replay_parse(&replay, file)) {
    return;
  }
  GUARD(replay.entry_count * sizeof(Session_Entry) <= file.count);
  for (usize index = 1; index < replay.entry_count; index++) {
    GUARD(replay.entries[index].tick >= replay.entries[index - 1].tick);
  }
  replay_destroy(&replay);
}

int LLVMFuzzerTestOneInput(u8 const *data, usize size) {
  parse((Bytes){.count = size, .data = data});
  if (size < sizeof(Session_Header)) {
    return 0;
  }
  Session_Header header;
  SDL_memcpy(&header, data, sizeof header);
  SDL_memcpy(header.magic, SESSION_MAGIC, sizeof header.magic);
  header.format = SESSION_FORMAT;
  Bytes const rest = {.count = size - sizeof header, .data = data + sizeof header};
  header.save_size = (u32)(header.save_size % (rest.count + 1));
  Bytes const save = {.count = header.save_size, .data = rest.data};
  u32 const checksum = session_checksum(&header, save);
  usize const count = size + sizeof checksum;
  u8 *file = SDL_malloc(count);
  GUARD(file != nullptr);
  SDL_memcpy(file, &header, sizeof header);
  if (rest.count > 0) {
    SDL_memcpy(file + sizeof header, rest.data, save.count);
    SDL_memcpy(file + sizeof header + save.count + sizeof checksum, rest.data + save.count,
               rest.count - save.count);
  }
  SDL_memcpy(file + sizeof header + save.count, &checksum, sizeof checksum);
  parse((Bytes){.count = count, .data = file});
  SDL_free(file);
  return 0;
}
