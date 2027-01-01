#include "engine/recorder/recorder.h"

#include <SDL3/SDL.h>

#include "base/types.h"

typedef struct {
  char riff[4];
  u32 size;
  char wave[4];
  char format_name[4];
  u32 format_size;
  u16 format;
  u16 channels;
  u32 rate;
  u32 byte_rate;
  u16 block_align;
  u16 bits;
  char data_name[4];
  u32 data_size;
} Wave_Header;

static_assert(sizeof(Wave_Header) == 44);

bool wave_save(char const *path, Wave_Frames frames, int rate) {
  u32 const data_size = (u32)(frames.count * sizeof(Wave_Frame));
  Wave_Header const header = {
      .riff = {'R', 'I', 'F', 'F'},
      .size = 36 + data_size,
      .wave = {'W', 'A', 'V', 'E'},
      .format_name = {'f', 'm', 't', ' '},
      .format_size = 16,
      .format = 3,
      .channels = 2,
      .rate = (u32)rate,
      .byte_rate = (u32)rate * 8,
      .block_align = 8,
      .bits = 32,
      .data_name = {'d', 'a', 't', 'a'},
      .data_size = data_size,
  };
  SDL_IOStream *file = SDL_IOFromFile(path, "wb");
  if (file == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot create the sound file: %s", SDL_GetError());
    return false;
  }
  bool const written = SDL_WriteIO(file, &header, sizeof header) == sizeof header &&
                       SDL_WriteIO(file, frames.data, data_size) == data_size;
  if (!SDL_CloseIO(file) || !written) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot write the sound file");
    return false;
  }
  return true;
}
