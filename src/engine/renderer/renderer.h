#pragma once

#include <SDL3/SDL.h>

#include "base/bytes.h"
#include "base/types.h"
#include "base/vector.h"

constexpr SDL_GPUTextureFormat PICTURE_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

typedef enum Target_Result {
  TARGET_READY,
  TARGET_SKIPPED,
  TARGET_FAILED,
} Target_Result;

typedef struct {
  SDL_GPUDevice *device;
  SDL_Window *window;
} Renderer;

typedef struct {
  SDL_GPUCommandBuffer *commands;
  SDL_GPUTexture *output;
  Int2 size;
} Target;

typedef struct {
  u8 r;
  u8 g;
  u8 b;
  u8 a;
} Pixel;

typedef struct {
  Int2 size;
  usize count;
  Pixel *pixels COUNTED_BY(count);
} Image;

typedef struct {
  Bytes code;
  u32 samplers;
  u32 storage_buffers;
  u32 uniform_buffers;
} Shader;

typedef struct {
  SDL_GPUBuffer *buffer;
  SDL_GPUTransferBuffer *transfer;
  u32 size;
} Stream;

[[nodiscard]] bool renderer_init(Renderer *renderer, SDL_Window *window);
void renderer_wait(Renderer *renderer);
void renderer_destroy(Renderer *renderer);
[[nodiscard]] char const *renderer_gpu(Renderer const *renderer);
void renderer_driver(Renderer const *renderer, usize size, char text[]);
[[nodiscard]] bool renderer_report(char const *message);

[[nodiscard]] Target_Result window_begin(Renderer *renderer, Target *target);
[[nodiscard]] bool window_end(Target *target);
void target_show(Target *target, SDL_GPUTexture *picture, SDL_Rect source, SDL_Rect output,
                 SDL_FColor background);
[[nodiscard]] bool capture_begin(Renderer *renderer, Int2 size, Target *target);
[[nodiscard]] bool capture_end(Renderer *renderer, Target *target, Image *image);

[[nodiscard]] bool image_decode(Bytes png, Image *image);
[[nodiscard]] bool image_save(Image const *image, char const *path);
void image_free(Image *image);

[[nodiscard]] SDL_GPUTexture *texture_create(Renderer *renderer, Int2 size,
                                             SDL_GPUTextureUsageFlags usage,
                                             SDL_GPUTextureFormat format);
[[nodiscard]] SDL_GPUTexture *texture_load(Renderer *renderer, Bytes png);
[[nodiscard]] bool stream_create(Renderer *renderer, SDL_GPUBufferUsageFlags usage, u32 size,
                                 Stream *stream);
void stream_destroy(Renderer *renderer, Stream *stream);
[[nodiscard]] void *stream_map(Renderer *renderer, Stream *stream);
void stream_upload(Renderer *renderer, SDL_GPUCommandBuffer *commands, Stream *stream, u32 size);
[[nodiscard]] SDL_GPUGraphicsPipeline *pipeline_create(Renderer *renderer, Shader const *vertex,
                                                       Shader const *fragment,
                                                       SDL_GPUGraphicsPipelineCreateInfo info);
