---
name: add-renderer
description: Facts for a renderer on SDL_GPU in this game - where it connects, the bindings of shaders, pictures in the checks, and what fails silently. Use when the game must draw something for the first time, or when you change shaders, pipelines, textures or picture capture.
---

# Add a renderer

The design belongs to the game: 2D or 3D, the passes, the formats and the order of the work. Ask the owner what "Design" in `README.md` does not answer,
mainly the oldest GPU and if there is a browser version. This skill has only the facts that the code does not show.

## Where it connects

- Data goes one way: rules, `view_update`, `Frame`, host, renderer. Put what to draw in `Frame` in `src/shared/frame.h`, with a limit and a count like
  `sounds`, and clear it in `frame_clear`. The renderer is in `src/renderer`, and `rake lint:layers` stops it if it includes the game, the view or the host.
- Movement is smooth on a fast display only if the view mixes the last two ticks with `ViewInput.tick_fraction`.
- Pictures and meshes that `src/view` embeds and gives in `Assets` in `src/shared/api.h` reload while the game runs. What the renderer embeds, also shaders, does not.
- `app_load_assets` runs again after each reload, and `app_stop` also after a start that failed halfway.
- The swapchain can wait for the display, and then `wait_for_next_frame` is not necessary. Still wait when there is no swapchain texture, or a minimized window uses a whole core.
- Count only presented frames in `App.frames`. If not, `rake smoke` passes without a picture.

## Shaders

Each build compiles `src/**/<name>.{vert,frag,comp}.slang` with `vertex_main`, `fragment_main` or `compute_main`. Embed `<name>.<stage>.msl` on Apple, `.wgsl` in
the browser and `.spv` on other systems. Names must be different in all folders.

SDL_GPU fixes the sets. Write them as `[[vk::binding(index, set)]]`. A wrong set, or a wrong count in `SDL_GPUShaderCreateInfo`, can give only a black picture:

| | Sampled textures, then storage textures, then storage buffers | Uniforms |
|---|---|---|
| Vertex | 0 | 1 |
| Fragment | 2 | 3 |
| Compute | 0 to read, 1 to write | 2 |

- Write `uint index : VERTEX_INDEX`, which the build defines, not `SV_VertexID`. That needs a feature of Vulkan that SDL_GPU does not turn on by itself.
- Slang makes SPIR-V 1.3, which needs Vulkan 1.1, but SDL asks for 1.0. Set `SDL_PROP_GPU_DEVICE_CREATE_VULKAN_OPTIONS_POINTER`.
- Matrices of `base/math.h` fit: columns, `mul(matrix, vector)`, y up, and depth from 0 to 1.

## Pictures in the checks

- Let `src/host/record.c` write `picture.png` next to `sound.wav`, with a fixed size. `rake reference:check`, `reference:web` and `windows:reference` then compare it.
  Look at it yourself, and show it to the owner, who decides about `rake reference:update`.
- `-record` has no window, but SDL_GPU needs the video system of SDL. On Linux without a display, set `SDL_HINT_VIDEO_DRIVER` to `offscreen`.
- Draw in a texture of your own and copy it to the swapchain, whose format is different on each system. Then the window and the picture use the same passes.

## Systems

- Turn on the debug device in the configs `dev` and `ubsan`. Only it finds a wrong usage of textures and buffers, and the smoke tests fail on its messages.
- Containers and the CI have a software Vulkan driver, and ASan stops its JIT on Linux. Set `LINUX_SMOKE_CONFIG = :ubsan` in `rakelib/containers.rake`.
- SDL_GPU of SDL 3.4 does not work in a browser. Use WebGL 2 or WebGPU directly there.

## Traps

- Set `cycle = true` when you write to a texture or buffer in each frame. Without it, the GPU can still read the old content.
- The swapchain texture can be null without an error, for example when the window is minimized. Submit the command buffer and skip the frame.
- Only the depth format `D16_UNORM` is on every GPU. Ask `SDL_GPUTextureSupportsFormat` for others.

At the end, write in `CLAUDE.md` what the renderer is now, and in the skills `add-content` and `verify-change` what changes together and how to check a picture.
Then remove what this skill no longer needs to say.
