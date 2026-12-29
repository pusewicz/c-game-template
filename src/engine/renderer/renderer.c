#include "engine/renderer/renderer.h"

#include "base/types.h"
#include "engine/renderer/renderer_internal.h"

static constexpr u32 VULKAN_1_1 = 1u << 22 | 1u << 12;

#ifdef GPU_DEBUG
static constexpr bool DEBUG_DEVICE = true;
#else
static constexpr bool DEBUG_DEVICE = false;
#endif

bool renderer_report(char const *message) {
  SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", message, SDL_GetError());
  return false;
}

static SDL_GPUDevice *create_device(void) {
  SDL_PropertiesID const properties = SDL_CreateProperties();
  SDL_GPUVulkanOptions vulkan = {.vulkan_api_version = VULKAN_1_1};
  SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, DEBUG_DEVICE);
  SDL_SetBooleanProperty(properties, SHADER_PROPERTY, true);
  SDL_SetPointerProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_VULKAN_OPTIONS_POINTER, &vulkan);
  SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(properties);
  SDL_DestroyProperties(properties);
  return device;
}

bool renderer_init(Renderer *renderer, SDL_Window *window) {
  if (window == nullptr) {
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
#ifdef __linux__
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
#endif
  }
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    return renderer_report("Cannot start the SDL video system");
  }
  renderer->device = create_device();
  if (renderer->device == nullptr) {
    return renderer_report("Cannot create the GPU device");
  }
  if (window != nullptr) {
    if (!SDL_ClaimWindowForGPUDevice(renderer->device, window)) {
      return renderer_report("Cannot connect the GPU and the window");
    }
    renderer->window = window;
  }
  return true;
}

void renderer_wait(Renderer *renderer) {
  if (renderer->device != nullptr && !SDL_WaitForGPUIdle(renderer->device)) {
    (void)renderer_report("Cannot wait for the GPU");
  }
}

void renderer_destroy(Renderer *renderer) {
  if (renderer->device != nullptr) {
    renderer_wait(renderer);
    if (renderer->window != nullptr) {
      SDL_ReleaseWindowFromGPUDevice(renderer->device, renderer->window);
    }
    SDL_DestroyGPUDevice(renderer->device);
  }
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  *renderer = (Renderer){};
}

static char const *device_text(Renderer const *renderer, char const *property,
                               char const *missing) {
  return SDL_GetStringProperty(SDL_GetGPUDeviceProperties(renderer->device), property, missing);
}

char const *renderer_gpu(Renderer const *renderer) {
  return device_text(renderer, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown");
}

void renderer_driver(Renderer const *renderer, usize size, char text[]) {
  SDL_snprintf(text, size, "%s %s %s", SDL_GetGPUDeviceDriver(renderer->device),
               device_text(renderer, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, ""),
               device_text(renderer, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, ""));
  usize length = SDL_strlen(text);
  while (length > 0 && text[length - 1] == ' ') {
    length -= 1;
    text[length] = '\0';
  }
}

bool renderer_submit(SDL_GPUCommandBuffer *commands) {
  return SDL_SubmitGPUCommandBuffer(commands) || renderer_report("Cannot submit the frame");
}

Target_Result window_begin(Renderer *renderer, Target *target) {
  GUARD(renderer->window != nullptr);
  *target = (Target){.commands = SDL_AcquireGPUCommandBuffer(renderer->device)};
  if (target->commands == nullptr) {
    (void)renderer_report("Cannot create a command buffer");
    return TARGET_FAILED;
  }
  u32 width = 0;
  u32 height = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(target->commands, renderer->window, &target->output,
                                             &width, &height)) {
    (void)renderer_report("Cannot get a window picture");
    (void)renderer_submit(target->commands);
    return TARGET_FAILED;
  }
  if (target->output == nullptr) {
    return renderer_submit(target->commands) ? TARGET_SKIPPED : TARGET_FAILED;
  }
  target->size = (Int2){(int)width, (int)height};
  return TARGET_READY;
}

bool window_end(Target *target) {
  return renderer_submit(target->commands);
}

static SDL_GPUBlitRegion blit_region(SDL_GPUTexture *texture, SDL_Rect area) {
  return (SDL_GPUBlitRegion){
      .texture = texture,
      .x = (u32)area.x,
      .y = (u32)area.y,
      .w = (u32)area.w,
      .h = (u32)area.h,
  };
}

void target_show(Target *target, SDL_GPUTexture *picture, SDL_Rect source, SDL_Rect output,
                 SDL_FColor background) {
  SDL_GPUBlitInfo const info = {
      .source = blit_region(picture, source),
      .destination = blit_region(target->output, output),
      .load_op = SDL_GPU_LOADOP_CLEAR,
      .clear_color = background,
      .filter = SDL_GPU_FILTER_NEAREST,
  };
  SDL_BlitGPUTexture(target->commands, &info);
}

bool capture_begin(Renderer *renderer, Int2 size, Target *target) {
  *target = (Target){
      .size = size,
      .output = texture_create(renderer, size, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, PICTURE_FORMAT)};
  if (target->output == nullptr) {
    return false;
  }
  target->commands = SDL_AcquireGPUCommandBuffer(renderer->device);
  if (target->commands == nullptr) {
    SDL_ReleaseGPUTexture(renderer->device, target->output);
    return renderer_report("Cannot create a command buffer");
  }
  return true;
}

static void copy_from_texture(Target const *target, SDL_GPUTransferBuffer *download) {
  SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(target->commands);
  SDL_GPUTextureRegion const region = {
      .texture = target->output,
      .w = (u32)target->size.x,
      .h = (u32)target->size.y,
      .d = 1,
  };
  SDL_GPUTextureTransferInfo const transfer = {.transfer_buffer = download};
  SDL_DownloadFromGPUTexture(pass, &region, &transfer);
  SDL_EndGPUCopyPass(pass);
}

[[nodiscard]] static bool submit_and_wait(Renderer *renderer, SDL_GPUCommandBuffer *commands) {
  SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
  if (fence == nullptr) {
    return renderer_report("Cannot submit the frame");
  }
  bool const complete = SDL_WaitForGPUFences(renderer->device, true, &fence, 1);
  SDL_ReleaseGPUFence(renderer->device, fence);
  return complete || renderer_report("The GPU did not complete the frame");
}

[[nodiscard]] static bool read_pixels(Renderer *renderer, SDL_GPUTransferBuffer *download,
                                      Int2 size, Image *image) {
  void const *mapped = SDL_MapGPUTransferBuffer(renderer->device, download, false);
  if (mapped == nullptr) {
    return renderer_report("Cannot read the picture");
  }
  usize const count = (usize)size.x * (usize)size.y;
  Pixel *pixels = SDL_calloc(count, sizeof *pixels);
  GUARD(pixels != nullptr);
  SDL_memcpy(pixels, mapped, count * sizeof *pixels);
  SDL_UnmapGPUTransferBuffer(renderer->device, download);
  *image = (Image){.size = size, .count = count, .pixels = pixels};
  return true;
}

bool capture_end(Renderer *renderer, Target *target, Image *image) {
  Int2 const size = target->size;
  u32 const bytes = (u32)size.x * (u32)size.y * (u32)sizeof(Pixel);
  SDL_GPUTransferBuffer *download =
      transfer_create(renderer, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes);
  if (download != nullptr) {
    copy_from_texture(target, download);
  }
  bool const submitted = submit_and_wait(renderer, target->commands);
  bool const read =
      submitted && download != nullptr && read_pixels(renderer, download, size, image);
  SDL_ReleaseGPUTransferBuffer(renderer->device, download);
  SDL_ReleaseGPUTexture(renderer->device, target->output);
  return read;
}
