#include "passes/sprite.h"

#include "base/types.h"

enum {
  VERTICES_PER_SPRITE = 6
};

static u8 const VERTEX_SHADER[] = {
#ifdef __APPLE__
#embed "sprite.vert.msl"
#else
#embed "sprite.vert.spv"
#endif
};

static u8 const FRAGMENT_SHADER[] = {
#ifdef __APPLE__
#embed "sprite.frag.msl"
#else
#embed "sprite.frag.spv"
#endif
};

static Vec2 const CORNERS[VERTICES_PER_SPRITE] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};

typedef struct {
  Vec2 position;
  Vec2 texel;
  Color color;
} Vertex;

static SDL_GPUSampler *create_sampler(Renderer *base) {
  SDL_GPUSamplerCreateInfo const info = {
      .min_filter = SDL_GPU_FILTER_NEAREST,
      .mag_filter = SDL_GPU_FILTER_NEAREST,
      .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
      .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
      .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
      .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
  };
  SDL_GPUSampler *sampler = SDL_CreateGPUSampler(base->device, &info);
  if (sampler == nullptr) {
    (void)renderer_report("Cannot create the sampler");
  }
  return sampler;
}

static SDL_GPUGraphicsPipeline *create_pipeline(Renderer *base) {
  Shader const vertex = {
      .code = {.count = sizeof VERTEX_SHADER, .data = VERTEX_SHADER},
      .uniform_buffers = 1,
  };
  Shader const fragment = {
      .code = {.count = sizeof FRAGMENT_SHADER, .data = FRAGMENT_SHADER},
      .samplers = 1,
  };
  SDL_GPUVertexBufferDescription const buffer = {
      .pitch = sizeof(Vertex),
      .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
  };
  SDL_GPUVertexAttribute const attributes[] = {
      {.location = 0,
       .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
       .offset = offsetof(Vertex, position)},
      {.location = 1,
       .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
       .offset = offsetof(Vertex, texel)},
      {.location = 2,
       .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
       .offset = offsetof(Vertex, color)},
  };
  SDL_GPUColorTargetDescription const target = {
      .format = PICTURE_FORMAT,
      .blend_state =
          {
              .enable_blend = true,
              .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
              .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
              .color_blend_op = SDL_GPU_BLENDOP_ADD,
              .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
              .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
              .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
          },
  };
  SDL_GPUGraphicsPipelineCreateInfo const info = {
      .vertex_input_state =
          {
              .vertex_buffer_descriptions = &buffer,
              .num_vertex_buffers = 1,
              .vertex_attributes = attributes,
              .num_vertex_attributes = SDL_arraysize(attributes),
          },
      .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
      .target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
  };
  return pipeline_create(base, &vertex, &fragment, info);
}

bool sprite_pass_init(Sprite_Pass *pass, Renderer *base) {
  usize const size = (usize)MAX_SPRITES * VERTICES_PER_SPRITE * sizeof(Vertex);
  if (!stream_create(base, SDL_GPU_BUFFERUSAGE_VERTEX, (u32)size, &pass->vertices)) {
    return false;
  }
  pass->sampler = create_sampler(base);
  pass->pipeline = create_pipeline(base);
  return pass->sampler != nullptr && pass->pipeline != nullptr;
}

bool sprite_pass_load(Sprite_Pass *pass, Renderer *base, Bytes atlas) {
  SDL_GPUTexture *loaded = texture_load(base, atlas);
  if (loaded == nullptr) {
    return false;
  }
  SDL_ReleaseGPUTexture(base->device, pass->atlas);
  pass->atlas = loaded;
  return true;
}

void sprite_pass_destroy(Sprite_Pass *pass, Renderer *base) {
  SDL_ReleaseGPUGraphicsPipeline(base->device, pass->pipeline);
  SDL_ReleaseGPUSampler(base->device, pass->sampler);
  SDL_ReleaseGPUTexture(base->device, pass->atlas);
  stream_destroy(base, &pass->vertices);
}

[[nodiscard]] static bool upload_sprites(Sprite_Pass *pass, Renderer *base,
                                         SDL_GPUCommandBuffer *commands, Picture const *picture) {
  if (picture->sprite_count == 0) {
    return true;
  }
  Vertex *vertices = stream_map(base, &pass->vertices);
  if (vertices == nullptr) {
    return false;
  }
  for (int index = 0; index < picture->sprite_count; index++) {
    Sprite const *sprite = &picture->sprites[index];
    for (int corner = 0; corner < VERTICES_PER_SPRITE; corner++) {
      Vec2 const offset = CORNERS[corner];
      vertices[(usize)index * VERTICES_PER_SPRITE + (usize)corner] = (Vertex){
          .position = vec2_add(sprite->position, vec2_multiply(sprite->size, offset)),
          .texel = vec2_add(sprite->source, vec2_multiply(sprite->extent, offset)),
          .color = sprite->color,
      };
    }
  }
  u32 const count = (u32)picture->sprite_count * VERTICES_PER_SPRITE;
  stream_upload(base, commands, &pass->vertices, count * (u32)sizeof(Vertex));
  return true;
}

bool sprite_pass_draw(Sprite_Pass *pass, Renderer *base, SDL_GPUCommandBuffer *commands,
                      SDL_GPUTexture *output, Picture const *picture, SDL_GPULoadOp load_op) {
  if (!upload_sprites(pass, base, commands, picture)) {
    return false;
  }
  Color const background = picture->background;
  SDL_GPUColorTargetInfo const target = {
      .texture = output,
      .clear_color = {background.r, background.g, background.b, background.a},
      .load_op = load_op,
      .store_op = SDL_GPU_STOREOP_STORE,
      .cycle = load_op == SDL_GPU_LOADOP_CLEAR,
  };
  Vec2 const view_size = vec2_divide(vec2_from(picture->layout.pixels), (f32)picture->layout.scale);
  SDL_PushGPUVertexUniformData(commands, 0, &view_size, sizeof view_size);
  SDL_GPURenderPass *render = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
  if (picture->sprite_count > 0) {
    SDL_GPUBufferBinding const vertices = {.buffer = pass->vertices.buffer};
    SDL_GPUTextureSamplerBinding const atlas = {.texture = pass->atlas, .sampler = pass->sampler};
    SDL_BindGPUGraphicsPipeline(render, pass->pipeline);
    SDL_BindGPUVertexBuffers(render, 0, &vertices, 1);
    SDL_BindGPUFragmentSamplers(render, 0, &atlas, 1);
    SDL_DrawGPUPrimitives(render, (u32)picture->sprite_count * VERTICES_PER_SPRITE, 1, 0, 0);
  }
  SDL_EndGPURenderPass(render);
  return true;
}
