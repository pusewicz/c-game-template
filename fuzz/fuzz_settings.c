#include <SDL3/SDL.h>

#include "host/settings.h"

int LLVMFuzzerTestOneInput(u8 const *data, usize size);

int LLVMFuzzerTestOneInput(u8 const *data, usize size) {
  SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);
  Settings const settings = settings_parse((Bytes){.count = size, .data = data});
  char text[SETTINGS_TEXT_SIZE];
  settings_format(&settings, text);
  Settings const again =
      settings_parse((Bytes){.count = SDL_strlen(text), .data = (u8 const *)text});
  GUARD(settings_equal(&settings, &again));
  return 0;
}
