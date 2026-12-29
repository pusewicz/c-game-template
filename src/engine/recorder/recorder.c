#include "engine/recorder/recorder.h"

#include "base/types.h"

#include <signal.h>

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

bool video_start(Video *video, char const *path, Int2 size, int rate) {
  char size_text[32];
  char rate_text[16];
  SDL_snprintf(size_text, sizeof size_text, "%dx%d", size.x, size.y);
  SDL_snprintf(rate_text, sizeof rate_text, "%d", rate);
  char const *const command[] = {
      "ffmpeg", "-loglevel", "error",    "-y",      "-f", "rawvideo", "-pix_fmt", "rgba",
      "-s",     size_text,   "-r",       rate_text, "-i", "-",        "-c:v",     "libx264",
      "-crf",   "14",        "-pix_fmt", "yuv420p", path, nullptr,
  };
#ifdef SIGPIPE
  signal(SIGPIPE, SIG_IGN);
#endif
  SDL_PropertiesID const properties = SDL_CreateProperties();
  SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)(uptr)command);
  SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_APP);
  video->process = SDL_CreateProcessWithProperties(properties);
  SDL_DestroyProperties(properties);
  if (video->process == nullptr) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot start ffmpeg: %s", SDL_GetError());
    return false;
  }
  return true;
}

bool video_write(Video *video, Bytes pixels) {
  SDL_IOStream *input = SDL_GetProcessInput(video->process);
  while (pixels.count > 0) {
    usize const added = SDL_WriteIO(input, pixels.data, pixels.count);
    pixels = slice_from(pixels, added);
    if (added == 0) {
      if (SDL_GetIOStatus(input) != SDL_IO_STATUS_NOT_READY) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ffmpeg stopped: %s", SDL_GetError());
        return false;
      }
      SDL_Delay(1);
    }
  }
  return true;
}

bool video_finish(Video *video) {
  int code = -1;
  SDL_CloseIO(SDL_GetProcessInput(video->process));
  bool const ended = SDL_WaitProcess(video->process, true, &code);
  SDL_DestroyProcess(video->process);
  *video = (Video){};
  if (!ended || code != 0) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "ffmpeg failed with code %d", code);
    return false;
  }
  return true;
}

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
