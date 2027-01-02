---
name: add-renderer
description: Adds a renderer on SDL_GPU to this game, from a cleared window to the first sprite or mesh, with shaders, GPU validation and pictures in the checks. Use when the game has no renderer and must draw something, in 2D or 3D, or when you add shaders, depth, textures or picture capture.
---

# Add a renderer

Do the steps in this order. Each one ends with a proof, and a working step is a good commit if the owner wants one. Ask first: 2D or 3D, which systems,
and the oldest GPU. `README.md` may have the answers under "Design". If the owner wants something else than SDL_GPU, steps 1 and 5 still tell where it connects.

Ask also if the game needs a browser version. SDL_GPU of SDL 3.4 does not work there. SDL 3.6 plans a WebGPU driver, as an experiment, with
shaders in WGSL. For a browser version now, use WebGL 2 (OpenGL ES 3) or WebGPU directly.

The template had a 2D renderer on SDL_GPU. Commit `863b84d` has it, and `141e623` removed it. A game does not have this history, so get it from the template first. This adds no remote and no branch:

```
git fetch --no-tags https://github.com/pusewicz/c-game-template.git main
```

Then copy from them:

| Path in `863b84d` | Content |
|---|---|
| `src/engine/renderer` | device, swapchain, capture, textures, PNG, upload buffers, shaders and pipelines. It knows nothing of the game |
| `src/passes` | 2D: one sprite pass with an atlas, a picture in real pixels, and a scale in whole steps |
| `src/shared/picture.h`, `fit.h` | 2D: the list of sprites, the canvas and the letterbox |
| `src/host/app.c`, `record.c` | how the host calls them |
| `rakelib/shaders.rake` | the pinned Slang compiler |

`git show 863b84d:<path>` shows a file. If the commit is missing, run the fetch again.

## 1. Clear the window

1. Copy the base, and correct its includes:

   ```
   mkdir -p src/renderer
   git archive 863b84d src/engine/renderer | tar -x --strip-components=3 -C src/renderer
   ruby -i -pe '$_.gsub!("engine/renderer/", "renderer/")' src/renderer/*.[ch]
   ```

2. Add `target_clear` to `renderer.c` and `renderer.h`. Later, the first pass replaces it:

   ```c
   void target_clear(Target const *target, SDL_FColor color) {
     SDL_GPUColorTargetInfo const info = {
         .texture = target->output,
         .clear_color = color,
         .load_op = SDL_GPU_LOADOP_CLEAR,
         .store_op = SDL_GPU_STOREOP_STORE,
     };
     SDL_EndGPURenderPass(SDL_BeginGPURenderPass(target->commands, &info, 1, nullptr));
   }
   ```

3. `src/engine/platform/platform.c` and `.h`: copy `window_is_visible` back.
4. `src/host/app.h`: a `Renderer` in `App`.
5. `src/host/app.c`, with the old file as the example:
   - `app_start`: `renderer_init` after `module_init`, and the facts `GPU` and `Driver` for the crash report. Keep the fact `Video`: `smoke:crash` needs it.
   - `app_stop`: `renderer_destroy` after `audio_destroy` and before `module_destroy`. It must also work when the start failed halfway.
   - Copy `present` and the old `check_frame_limit`, and call `present` before it in `app_frame`. Count only presented frames, in `App.frames`.
     Use `target_clear` in place of `passes_draw`.
   - Remove `wait_for_next_frame`: the swapchain waits for the display. `present` still waits when the window is hidden.

Proof: `rake lint test:dev`, then `rake smoke`. The log has `GPU:` and `Driver:`, and says that 120 frames ran. `rake run` shows the color.
Smoke needs an unlocked display, because a locked one presents no frame.

## 2. Shaders

1. Copy the shader compiler, and give it the folder of the shaders:

   ```
   git show 863b84d:rakelib/shaders.rake > rakelib/shaders.rake
   ruby -i -pe '$_.sub!("src/passes/shaders", "src/renderer/shaders")' rakelib/shaders.rake
   ```

2. Make the shaders in `generated_ninja_text` in `rakelib/generated.rake`. Put this before the text:

   ```ruby
   shaders = shader_builds.map do |output, source, flags|
     "build #{output}: slang #{source} | #{[*FileList["#{SHADER_SOURCE_DIR}/*.slang"], SLANG_COMPILER].join(" ")}\n  flags = #{flags.join(" ")}\n"
   end
   ```

   Put `#{shaders.join}` at the end of the text, and this rule after `builddir`:

   ```
   rule slang
     command = #{SLANG_COMPILER} $in $flags -o $out
     description = SLANG $out
   ```

   In `make_generated`, stop if `SLANG_COMPILER` is missing. In the `Rakefile`, add `slang:install` to the task `setup`, and run it.
3. Change these lines. `GPU_DEBUG` is the name that the base uses for the debug device:
   - `rakelib/configs.rb`: add `-DGPU_DEBUG` to `defines` of `dev` and `ubsan`.
   - `rakelib/containers.rake`: `LINUX_SMOKE_CONFIG = :ubsan`.
4. Write `<name>.vert.slang` with `vertex_main` and `<name>.frag.slang` with `fragment_main`. Embed `.msl` on Apple and `.spv` on other systems, as `src/passes/sprite.c` does.

SDL_GPU fixes the sets of the bindings. A wrong set gives a black picture or a validation error:

| | Textures and storage | Uniforms |
|---|---|---|
| Vertex | `[[vk::binding(n, 0)]]` | `[[vk::binding(n, 1)]]` |
| Fragment | `[[vk::binding(n, 2)]]` | `[[vk::binding(n, 3)]]` |

The counts in `Shader` (`samplers`, `storage_buffers`, `uniform_buffers`) must be the same as in the shader. Clip space has y up and z from 0 to 1.

Proof: `rake lint test:layers`, and `rake smoke` with "Metal GPU Validation Enabled" in the log on macOS. An include of `host/app.h` in `src/renderer` must fail in `rake lint:layers`.

## 3. Draw the game

The data goes one way: the rules, then `view_update`, then `Frame`, then the host, then the renderer. The renderer never reads the state of the game.

1. Put the data to draw in `Frame` in `src/shared/frame.h` as arrays with a limit and a count, like `sounds`. Clear the counts in `frame_clear`.
2. Fill it in `view_update`. Keep the position of the last tick in the state, and mix both with `View_Input.tick_fraction`. Without this, movement is not smooth on a fast display.
3. Put pictures and meshes in `Assets` in `src/shared/api.h`, embed them in `src/view`, and load them in `app_load_assets`. Then they reload while the game runs.
   Shaders that the renderer embeds do not reload: start the game again.
4. Draw in a texture of your own, and show it with `target_show`. The format of the swapchain is different on each system, and a capture uses the same pass.
   The size comes from `target->size`, in real pixels. Read it in each frame, and make the textures again when it changes.

### 2D

Copy `src/passes/sprite.c` and its shaders, `src/shared/picture.h` and `fit.h` with their `.c` files. Choose the canvas in `picture.h`.
For pixel art keep `SDL_GPU_FILTER_NEAREST` and whole steps.

### 3D

- Use a depth texture of the same size, with `SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET`. `SDL_GPU_TEXTUREFORMAT_D16_UNORM` is on every GPU. Ask
  `SDL_GPUTextureSupportsFormat` before you use `D32_FLOAT` or `D24_UNORM`.
- In the pipeline set `depth_stencil_state` (`compare_op`, `enable_depth_test`, `enable_depth_write`), and in `target_info` both `depth_stencil_format` and
  `has_depth_stencil_target`. Give the target to `SDL_BeginGPURenderPass` with `clear_depth = 1`, `SDL_GPU_LOADOP_CLEAR` and `cycle = true`.
- Take matrices from `base/math.h`. Its projections have depth from 0 to 1, as SDL_GPU needs. Shaders read them in column order, and use `mul(matrix, vector)`. Write a test for a movement and for the near and far limit.
- Start with two triangles that overlap, and draw the near one first. If the far one covers it, the depth test does not work.

Proof: step 4. Look at the picture yourself.

## 4. Pictures in the checks

1. Take `capture` and `record_picture` from `src/host/record.c` of `863b84d`. `renderer_init` with `nullptr` makes a device without a window. Choose a fixed size,
   because the references need one.
2. Run `rake record SECONDS=1`, and open `picture.png`. Show it to the owner.
3. Write `picture.png` next to `sound.wav`. `rake reference:check` then compares it with a tolerance, because GPUs are not equal to the last bit.
   `reference:web` and `windows:reference` do the same. Only the owner decides about `rake reference:update`.

Proof: `rake reference:check`, and it must fail after you change a color.

## 5. All systems

Containers and CI computers have no GPU, so they have a software Vulkan driver. On a Windows without a GPU, `rake windows:vulkan` installs it.

- ASan stops the JIT of that driver on Linux. So `LINUX_SMOKE_CONFIG` in step 2 is `:ubsan`.
- Slang makes SPIR-V 1.3 at least, which needs Vulkan 1.1. `create_device` asks for it, because SDL asks for 1.0.

Proof: `rake smoke:crash`, and `rake smoke:linux` and `rake smoke:windows` if Docker runs. Then `rake check`. Say which systems nobody tested.

## At the end

- Write the section "Renderer" in `CLAUDE.md` again: what the renderer is now, not how to add it.
- Write in the skill `add-content` which files change together for a picture, a mesh and a shader. Add looking at a picture to `verify-change`.
- Remove this skill, if the owner agrees.

## Traps

- Only the debug device finds a wrong usage of textures and buffers. Test with a debug build.
- SDL_GPU needs the SDL video system, also for `-record`.
- On macOS, `rake instruments TEMPLATE="Metal System Trace"` shows the times of the CPU and the GPU for each frame.
- `SDL_Renderer` is not in the pinned SDL: `SDL_RENDER=OFF` in `rakelib/sdl.rake`.
- Set `cycle = true` when you write to a texture or buffer in each frame. Without it, the GPU can still read the old content.
- The swapchain texture can be null without an error, for example when the window is minimized. Submit the command buffer and skip the frame.
- Do not use the device in the game, the view or an audio callback.
