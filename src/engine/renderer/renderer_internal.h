#pragma once

#include "base/types.h"
#include "engine/renderer/renderer.h"

#ifdef __APPLE__
#define SHADER_PROPERTY SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_MSL
#else
#define SHADER_PROPERTY SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_SPIRV
#endif

[[nodiscard]] bool renderer_submit(SDL_GPUCommandBuffer *commands);
[[nodiscard]] SDL_GPUTransferBuffer *transfer_create(Renderer *renderer,
                                                     SDL_GPUTransferBufferUsage usage, u32 size);
