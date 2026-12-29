#include "base/types.h"
#include "engine/renderer/renderer.h"

#include "engine/renderer/renderer_internal.h"

SDL_GPUTexture *texture_create(Renderer *renderer, Int2 size, SDL_GPUTextureUsageFlags usage,
                               SDL_GPUTextureFormat format) {
  SDL_GPUTextureCreateInfo const info = {
      .type = SDL_GPU_TEXTURETYPE_2D,
      .format = format,
      .usage = usage,
      .width = (u32)size.x,
      .height = (u32)size.y,
      .layer_count_or_depth = 1,
      .num_levels = 1,
  };
  SDL_GPUTexture *texture = SDL_CreateGPUTexture(renderer->device, &info);
  if (texture == nullptr) {
    (void)renderer_report("Cannot create a texture");
  }
  return texture;
}

SDL_GPUTransferBuffer *transfer_create(Renderer *renderer, SDL_GPUTransferBufferUsage usage,
                                       u32 size) {
  SDL_GPUTransferBufferCreateInfo const info = {.usage = usage, .size = size};
  SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(renderer->device, &info);
  if (buffer == nullptr) {
    (void)renderer_report("Cannot create a transfer buffer");
  }
  return buffer;
}

[[nodiscard]] static bool copy_to_texture(Renderer *renderer, SDL_GPUTransferBuffer *buffer,
                                          SDL_GPUTexture *texture, Image const *image) {
  void *mapped = SDL_MapGPUTransferBuffer(renderer->device, buffer, false);
  if (mapped == nullptr) {
    return renderer_report("Cannot map the texture");
  }
  SDL_memcpy(mapped, image->pixels, image->count * sizeof(Pixel));
  SDL_UnmapGPUTransferBuffer(renderer->device, buffer);
  SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(renderer->device);
  if (commands == nullptr) {
    return renderer_report("Cannot create a command buffer");
  }
  SDL_GPUTextureTransferInfo const source = {.transfer_buffer = buffer};
  SDL_GPUTextureRegion const region = {
      .texture = texture,
      .w = (u32)image->size.x,
      .h = (u32)image->size.y,
      .d = 1,
  };
  SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands);
  SDL_UploadToGPUTexture(pass, &source, &region, false);
  SDL_EndGPUCopyPass(pass);
  return renderer_submit(commands);
}

[[nodiscard]] static bool upload_texture(Renderer *renderer, SDL_GPUTexture *texture,
                                         Image const *image) {
  u32 const size = (u32)(image->count * sizeof(Pixel));
  SDL_GPUTransferBuffer *buffer =
      transfer_create(renderer, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, size);
  bool const copied = buffer != nullptr && copy_to_texture(renderer, buffer, texture, image);
  SDL_ReleaseGPUTransferBuffer(renderer->device, buffer);
  return copied;
}

SDL_GPUTexture *texture_load(Renderer *renderer, Bytes png) {
  Image image;
  if (!image_decode(png, &image)) {
    return nullptr;
  }
  SDL_GPUTexture *texture =
      texture_create(renderer, image.size, SDL_GPU_TEXTUREUSAGE_SAMPLER, PICTURE_FORMAT);
  if (texture != nullptr && !upload_texture(renderer, texture, &image)) {
    SDL_ReleaseGPUTexture(renderer->device, texture);
    texture = nullptr;
  }
  image_free(&image);
  return texture;
}

bool stream_create(Renderer *renderer, SDL_GPUBufferUsageFlags usage, u32 size, Stream *stream) {
  *stream = (Stream){
      .size = size,
      .transfer = transfer_create(renderer, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, size),
  };
  if (stream->transfer == nullptr) {
    return false;
  }
  SDL_GPUBufferCreateInfo const info = {.usage = usage, .size = size};
  stream->buffer = SDL_CreateGPUBuffer(renderer->device, &info);
  if (stream->buffer == nullptr) {
    stream_destroy(renderer, stream);
    return renderer_report("Cannot create a buffer");
  }
  return true;
}

void stream_destroy(Renderer *renderer, Stream *stream) {
  SDL_ReleaseGPUBuffer(renderer->device, stream->buffer);
  SDL_ReleaseGPUTransferBuffer(renderer->device, stream->transfer);
  *stream = (Stream){};
}

void *stream_map(Renderer *renderer, Stream *stream) {
  void *mapped = SDL_MapGPUTransferBuffer(renderer->device, stream->transfer, true);
  if (mapped == nullptr) {
    (void)renderer_report("Cannot map a buffer");
  }
  return mapped;
}

void stream_upload(Renderer *renderer, SDL_GPUCommandBuffer *commands, Stream *stream, u32 size) {
  GUARD(size <= stream->size);
  SDL_UnmapGPUTransferBuffer(renderer->device, stream->transfer);
  SDL_GPUTransferBufferLocation const source = {.transfer_buffer = stream->transfer};
  SDL_GPUBufferRegion const region = {.buffer = stream->buffer, .size = size};
  SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands);
  SDL_UploadToGPUBuffer(pass, &source, &region, true);
  SDL_EndGPUCopyPass(pass);
}

static SDL_GPUShader *create_shader(Renderer *renderer, Shader const *shader, char const *entry,
                                    SDL_GPUShaderStage stage) {
  SDL_GPUShaderCreateInfo const info = {
      .code = shader->code.data,
      .code_size = shader->code.count,
      .entrypoint = entry,
      .format = SHADER_FORMAT,
      .stage = stage,
      .num_samplers = shader->samplers,
      .num_storage_buffers = shader->storage_buffers,
      .num_uniform_buffers = shader->uniform_buffers,
  };
  SDL_GPUShader *created = SDL_CreateGPUShader(renderer->device, &info);
  if (created == nullptr) {
    (void)renderer_report("Cannot create a shader");
  }
  return created;
}

SDL_GPUGraphicsPipeline *pipeline_create(Renderer *renderer, Shader const *vertex,
                                         Shader const *fragment,
                                         SDL_GPUGraphicsPipelineCreateInfo info) {
  SDL_GPUGraphicsPipeline *pipeline = nullptr;
  info.vertex_shader = create_shader(renderer, vertex, "vertex_main", SDL_GPU_SHADERSTAGE_VERTEX);
  info.fragment_shader =
      create_shader(renderer, fragment, "fragment_main", SDL_GPU_SHADERSTAGE_FRAGMENT);
  if (info.vertex_shader != nullptr && info.fragment_shader != nullptr) {
    pipeline = SDL_CreateGPUGraphicsPipeline(renderer->device, &info);
    if (pipeline == nullptr) {
      (void)renderer_report("Cannot create a pipeline");
    }
  }
  SDL_ReleaseGPUShader(renderer->device, info.vertex_shader);
  SDL_ReleaseGPUShader(renderer->device, info.fragment_shader);
  return pipeline;
}
