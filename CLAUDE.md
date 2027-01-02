# C Game Template

A generic base for one game in C23 on SDL3, for 2D and 3D games alike. It has no renderer, no menu, no text and no example game: each game builds its own. `README.md` tells how to start a game.

## Rules

- A game can change each file: the engine, the host, the build, the checks, the packages, the CI and this file. Do not refuse or avoid a change because of its folder.
- The rules below describe the design of now. If the owner wants a different design, change the code, its check and the rule here together.
- Do all work through Rake. `rake -T` lists the tasks. Add a task when a command is necessary more than once.
- Do not write comments in code. The owner writes them by hand: do not remove or change those. If a change makes one wrong, put `// TODO-UPDATE-COMMENT: <reason>` and `// ---` above it.
- `GAME:` marks a part that a new game replaces. `rake game:todo` lists them. The person removes a mark when the part is done.
- Use two spaces in all files, never tabs. Write imperative, procedural C23. `rake fmt` formats.
- Use the types of `src/base/types.h`: `u8` to `u64`, `i8` to `i64`, `usize`, `isize`, `uptr`, `f32`, `f64`. `int` is for small counts and indexes. `rake lint:types` checks this.
- Types are `PascalCase`, like `GameState`, with acronyms in capitals, like `LoopID`. Functions and variables are `snake_case`, constants and enum values `UPPER_CASE`. Write `const` after the type.
- `GUARD` stops also in release builds. Use it for each rule that must be true. Give a pointer in a struct its length with `COUNTED_BY`.
- Pass data with its length as a slice of `src/base/slice.h`: `DEFINE_SLICE`, `slice_of`, `slice_at`, `slice_range`, `slice_from`. They check the limits also in
  release builds. Only `src/base` calculates pointers.
- Make a table for an enum with an X list, and check it with `ENUM_LIST_IS_COMPLETE`. Then a missing entry stops the build.
- A union has a `kind` and a union `as`. Read it only with `variant_get`, which checks the kind.
- Give each sort of id its own type with `DEFINE_ID`. Use `DEFINE_POOL` for things that come and go: a released id is never valid again.
- Release memory with `FREE_LATER`, `CLOSE_LATER` or `DEFER(function)`. If a function gives the memory away, set the variable to `nullptr` first.
- Write `[[nodiscard]]` for each function that returns `bool`. `rake lint:safety` checks this, pointers, unions, `malloc` and the text functions without a length.
- Put the length before the array in the parameters. Use `ckd_add` and `ckd_mul` for sizes from outside.
- Set a union with `= {}`, and then its fields. `{.type = x}` leaves the other bytes undefined in GCC 15 and later.
- The tests of host and engine use the small game in `tests/stand_in.h`, never the rules of `src/game`. So a game can change its rules, and these tests still pass.
  Only the check of the save samples in `tests/test_host.c` uses the real game.
- Do not remove a warning flag or a sanitizer to make a check pass.
- Use SDL3, miniaudio, Handmade Math, the client of Tracy and three files of stb only: `stb_truetype.h`, `stb_rect_pack.h` and `stb_vorbis.c`. Do not add SDL_mixer, SDL_ttf or SDL_image.
  SDL reads and writes PNG with `SDL_LoadPNG` and `SDL_SavePNG`.
- The sources of miniaudio, stb, Handmade Math and Tracy are in `vendor`, unchanged. Never edit or format them, and put no code of ours there. `vendor/README.md` has their versions.
  Our options are in `src`, next to the code that uses the library. The files in `LIBRARIES` of `rakelib/ninja.rb` contain a whole library, so they compile
  without our warnings. SDL is not there: `rake setup` downloads and builds it.
- `build/` and `.tools/` are generated, so an edit there is lost. Change the source or the task that makes the file.
- Change the state of an actor in one procedure, which also clears the timers of the old state.
- Each fact has one owner. If two numbers must fit, calculate one from the other, or test it.
- Saved enum values have fixed numbers, and saved fields have fixed sizes.
- When the owner asks for commits, make one for each working step.

## Commands

- `game.rb` sets the names and the version in the block of `Game.configure`. `rakelib/game_config.rb` has a rule for each setting, and a wrong one
  stops each Rake task. Read a setting with `Game.config.id`.
- `rake setup`: do all that is missing: ask for the linker, install the pinned SDL and the shader compiler Slang, and use the commit hook.
  Do this first, and again at any time.
  It does not build SDL if the system has the same or a newer one.
- `rake`: lint, test and build. `rake check`: the full gate, also without optimization, with the thread sanitizer and with the release flags.
- `rake lint:ruby` and `rake fmt:ruby`: RuboCop for the Rake files. They need `bundle install`. The rules are for Ruby 4.1, but the Rake files must also run on
  Ruby 3.3, which the Steam container has. Do not use newer syntax: RuboCop does not find it.
- `rake fuzz` and `rake leaks`: fuzz the parsers, and look for leaks.
- `rake config`: show compiler, linker, SDL, flags and environment variables of a build, and why. `CONFIG=release` and `PLATFORM=web-wasm32` choose another
  build, and `COMPILER=gcc-16` another compiler. It builds and installs nothing. Read this before you search the build files. Name a new
  variable of a Rake file also in `rakelib/config.rake`.
- `rake test:compiler COMPILER=gcc-16`: use another compiler. `rake windows:programs windows:test`: the tests for Windows, from Clang and GCC.
- `rake fmt lint:tidy lint:types lint:math lint:safety FILES=a.c:b.h`: format and check only these files.
- `rake compdb`: write `build/compile_commands.json` for clangd. Use the clangd of LLVM 23, not the one of Xcode or Swift.
- `rake lint:tidy` checks sources and headers, also for includes that are not used and for compiler warnings. `src/**/*_windows.c` and
  `*_web.c` are checked only by the compilers of their systems.
- `rake run`: hot reload. `rake run:release`: full speed.
- `rake debug`: the game in LLDB, with ASan, without optimization and without hot reload. It stops at a crash before the crash report.
  `ARGS="-bot -seed:7"` gives options to the game, here and in `rake instruments`.
- `rake instruments`: play the optimized game in Instruments of Xcode, and open the trace at the end (macOS only). Ctrl-C and `SECONDS=10` also end it.
  `TEMPLATE=Allocations` chooses another template. `xcrun xctrace list templates` lists them. `ARGS="-replay:<file>"` measures the same session again.
  `smoke:instruments` checks a trace.
- `rake run:profile`: hot reload with optimization, without sanitizers and with the Tracy profiler. `test:profile` and `smoke:profile` test this build.
- `rake record SEED=7 SECONDS=10`: play a bot game without a window, save `sound.wav` and print the state hash. The same seed and time give the same bytes.
- `rake playtest SEEDS=500`: the bot must finish each seed, and `game_is_valid` must accept each state. It prints a hash of the last states.
- `rake reference:check`: compare sound, states and pictures with `references`. `reference:web` does it in Chrome,
  and `windows:reference` on Windows. Only a person decides about `reference:update`.
- `rake speed`: measure the rules and the view. It warns above the limits in `game.rb`.
- `rake run:web`: build the browser version and serve it on this computer. `test:web`: the tests in Node. `smoke:web`: the page in headless Chrome.
- `rake smoke`: run frames in a window. `smoke:linux` and `smoke:windows` use Docker.
- `rake smoke:crash`: crash in four ways and check the reports. `-crash` ends with code 86 after the report. `-crash-to-system` gives the crash to the system,
  as a real crash does, and macOS opens a window. No task uses it.
- `rake replay FILE=...`: play a session of a player again. `replay:record` does it without a window.
- `rake app`, `rake package:macos`, `package:windows`, `package:linux`, `package:web`: make the packages. `app:release` notarizes.
- The binary takes `-help`. `-data:<folder>` uses other files for settings, save and logs.

## Hooks

- `.claude/hooks/check-c` formats and checks each C file after an edit by Claude Code or Serena. If C files changed since the prompt, also from a shell
  command, it runs `rake lint` before Claude finishes. A second failure only warns the user.
- For another edit tool, add its name to the matcher in `.claude/settings.json`. If it changes many files, add it also to `MANY_FILES_TOOLS`.
- `core.hooksPath` is relative, so each Git worktree uses its own `.githooks`. An absolute path to `.githooks` of a worktree of this repository also counts.
- In a Git worktree, `.tools` is a link to the one of the main checkout. Rake makes it, if the worktree has no `.tools`. All worktrees use one `rake setup`.
  A folder in `.tools` has the version in its name, and SDL also a hash of its build flags. Never change a folder there: another worktree can use it.

## Skills

- `verify-change`: prove a change. `release`: make a release.
- `add-renderer`: facts for a renderer on SDL_GPU. The design belongs to the game.

## Build

- Rake writes `build/<platform>/<config>/build.ninja` with `rakelib/ninja.rb`, and runs Ninja. The flags of each config are in `rakelib/configs.rb`.
- `src/host/main.c` is the game. All other files of `src` are linked in the game, the tests, the tools and the fuzz targets.
- `sdl_for` in `rakelib/sdl.rake` chooses SDL. Configs with `pinned_sdl` (release), other platforms and the CI use the pinned static SDL. Other configs
  use the shared SDL of the system, if `pkg-config` finds the pinned version or newer. `SDL=pinned` stops this.
- The build files belong to the game. Change them directly:
  - flags of a config, or a new config: `CONFIGS` in `rakelib/configs.rb`. `rake build:<name>` builds it. Flags of a system: `SYSTEMS` in `rakelib/ninja.rb`.
  - another SDL for a system: `SDL_RELEASES` in `rakelib/sdl.rake`. This system then never uses the SDL of the computer.
  - system packages: `packaging/ubuntu/setup.sh` and the `Dockerfile` of each container.
  - a generated file: a rule in `generated_ninja_text` in `rakelib/generated.rake`. `#embed` finds the file in `build/generated`.
  - what the files of a folder can include: `FOLDER_INCLUDES` in `rakelib/lint.rake`.
  - the config of `smoke:linux`: `LINUX_SMOKE_CONFIG` in `rakelib/containers.rake`. ASan stops the JIT of the software Vulkan driver, so a game with
    a renderer uses `:ubsan`.
- `rakelib/shaders.rake` pins the shader compiler Slang, which `rake setup` installs. Each build compiles `src/**/*.{vert,frag,comp}.slang` to
  `build/generated/<name>.<stage>.msl`, `.spv` and `.wgsl`. Other `.slang` files are only for `import`. Without shaders, the build never starts Slang.
  A system needs its checksum in `SLANG_CHECKSUMS`. To change what is compiled, change `SHADER_STAGES`, `SHADER_TARGETS` or `SHADER_FLAGS`.
- `.github/actions/setup` caches what the CI downloads: the packages of Ubuntu, `.tools`, the drivers for Windows, and the container images of
  `windows-build`. The Steam image is too large for the gain. The packages and images have the week in the key, so each week the first run
  downloads them again. Use this action in each job.
- `rakelib/linker.rake` chooses the linker, `system`, `lld` or `mold`: first `LINKER`, then the answer to the menu of `rake setup` or `rake linker` in
  `.tools/linker`, then `system`. Setup asks only in a terminal, and never in the CI. All worktrees share the answer. The configs `release` and `instruments`, packages,
  `test:compiler`, Windows and the browser always use their default linker. A changed linker links again, and compiles nothing.
- `rakelib/layouts.rb` asks Clang for the types, and writes their hashes in `build/generated/layouts.h`. Hot reload, saves and replays compare them.
- The config `instruments` is the release build with its debug information and full paths, so that Instruments shows lines. Never ship it:
  it has private paths, and an entitlement that lets other programs read its memory.
- The pinned compiler is Clang 23. Other compilers use the config `portable` with fewer warnings and no sanitizers.

## Layers

- `src/base` imports nothing. `src/shared` imports `base`. `src/game` imports `shared`. `src/view` imports `game` and `shared`.
- They must not use the engine, SDL or the C library. `rake lint:layers` compiles them for bare ARM64 without system headers, and reads the symbols
  of the objects. It permits only the functions in `LAYER_SYMBOLS` in `rakelib/lint.rake`.
- `src/base` is the small runtime of the project: types, guards, arena, slices, variants, ids, cleanup, hash, vectors and math. Add a part only when the code needs it.
- Time, seeds and memory come from the host. There is no `malloc` in these layers.
- Do not put changing globals in `shared`, `game` or `view`. The host and the library each have a copy. Use `static const` or a state.
- The host knows only `API` in `src/shared/api.h`. It never reads the game state.
- Random numbers of the rules come from `src/game/random.h`.
- Use the functions of `src/base/real.h` for `sin`, `cos`, `acos`, `exp`, `log` and `pow`. The C library gives different results on each system. `-ffp-contract=off` stops
  fused operations for the same reason.
- Vectors are in `src/base/vector.h`, matrices and quaternions in `src/base/math.h`, with names like `vec3_add` and `mat4_multiply`. `math.h` also has short
  names that choose the function from the type: `math_add`, `math_multiply`. All layers can use them. Angles are in radians, matrices have columns, the
  camera looks along minus Z, and depth goes from 0 to 1.
- Only `src/base/math.h` knows Handmade Math, and `rake lint:math` checks this. Its functions are in the header, so that they cost nothing in an optimized build.
  To use another library, change only that file. If a function is missing, add it there with our types.
- Never include `HandmadeMath.h` directly: `math.h` takes the functions of `real.h`, and replaces the fused operations of ARM. With it, Intel
  and ARM give the same bits. `tests/test_math.c` checks this. Another library must pass the same test, but its hash can be different.
- Only `src/engine/audio` knows miniaudio. Game and view send requests with the types of `src/shared`.
- Only the renderer uses `stb_truetype.h` and `stb_rect_pack.h`, through `src/engine/font/stb_truetype.h`. They make an atlas in memory, and need no GPU.
  `tests/test_font.c` shows the calls. stb does not check its files: give it only fonts and sounds that come with the game.

## Main loop

- SDL owns the main loop. `src/host/main.c` defines `SDL_MAIN_USE_CALLBACKS`, and has `SDL_AppInit`, `SDL_AppEvent`, `SDL_AppIterate` and `SDL_AppQuit`. There is no `main` and no
  event loop of ours: do not call `SDL_PollEvent`.
- `SDL_AppInit` also does the work of `-help` and `-record`, and then ends the program without a frame.
- `SDL_AppEvent` only writes in `Window`, and the next frame reads it. SDL can call it from another thread on phones. `GUARD` stops there, because `Window` has no lock.
- SDL also sends events and frames while the player moves or resizes the window. So `window_start_frame` waits until no mouse button is down before it fits the window to a changed display.
- `SDL_AppQuit` runs also when `SDL_AppInit` failed. SDL calls `SDL_Quit` after it.

## Hot reload

- Debug builds load `build/<platform>/dev/module`. Release builds link `src/module` directly.
- The states of game and view are separate memory blocks of the host. A changed layout resets only its own state. The log
  tells which state was kept.
- A change in `src/shared` can change the API. Then the host refuses the library: build and start again.
- Old libraries stay loaded, because a state can point to their constants.
- The view embeds the files in `assets` with `#embed`, so they reload too.
- The view finds events when it compares the rules with its last copy. Zero or many ticks in a frame are correct.

## Profiler

- Only the config `profile` has Tracy. It is for macOS and Linux. In all other builds `PROFILE_ZONE` makes no code, and Tracy is not compiled.
- Write `PROFILE_ZONE("Name");` from `base/profile.h` at the start of a scope. It measures until the scope ends. All layers can use it, also game and view.
- Only `src/engine/profiler` knows Tracy. The library of the hot reload gets the profiler from the host, as it gets the handler of `GUARD`.
- Tracy reads the names of the zones later, so this build does not unload old libraries, also not at the end.
- `Zone` must keep all fields of the zone of Tracy. If one is missing, zones do not end, and the game hangs at the end while a viewer is connected.
- Tracy records only while a viewer is connected, and accepts only viewers on the same computer. The viewer must have the version that `rake run:profile` prints.

## Renderer

There is none, but the checks are ready for one. If `-record` writes `picture.png` next to `sound.wav`, the references compare it, with a tolerance
of 2 of 255 for each color. Containers and the CI have a software Vulkan driver, and a message of the GPU validation fails the smoke tests.

The window stays empty, and some systems do not show an empty window (Wayland). The skill `add-renderer` has the facts for one on SDL_GPU.

- It belongs in `src/renderer`, and only the host calls it. `src/game` and `src/view` never know it: the view fills `Frame`, and the host gives that to the renderer.
- Until then, `wait_for_next_frame` in `src/host/app.c` limits the loop to 60 frames in a second.

## Browser

- `rakelib/emscripten.rake` pins Emscripten, and `rakelib/web.rake` builds with it. It has its own Clang, so the web build does not use the Clang of the system.
- SDL gives `SDL_AppIterate` to the browser, and then `main` returns. So all work after the game belongs in `SDL_AppQuit`.
- `BROWSER_TIMES_FRAMES` is true there. Never wait or sleep in a frame: it stops the page.
- A hidden tab gets no frames. `run_last_frame` in `src/host/main.c` runs one last frame, which pauses the game and the sound.
- When the player leaves the page, SDL ends the game with `SDL_EVENT_TERMINATING`. The browser sends this before it knows if the page closes.
- Pointers and `usize` have 32 bits. Do not save or hash them.
- Keep `-msimd128 -msse`. Without them, Handmade Math adds in another order, and the results differ from the other systems.
- There are no threads, so that the page needs no special headers from the server.
- `packaging/web/index.html.erb` mounts the folder of the player before `main`, and the browser stores it some frames after each write.
  Options are in the address: `?-bot&-seed:7`.
- Only `GUARD` writes a crash report. After a trap or a stack overflow, the page shows a message and the console has the call stack.
  A write to address zero does not stop the game in WebAssembly.
- The tests have no ASan there: `strlcpy` of Emscripten reads whole words, and ASan reports it.

## HiDPI

- SDL window sizes are pixels on Windows and X11, and points on macOS and Wayland. `src/engine/platform/display.c` converts them. Do not give SDL a size without it.
- A renderer uses real pixels, and reads `window_size` in each frame. Do not store it.
- SDL gives a mouse position in window units. Multiply it with the density of `window_scale` for pixels.
- `-display` writes sizes and scales to the log, and exits. A crash report has the last values.
- Windows reads the DPI awareness from `packaging/windows/game.manifest`, before SDL sets the same one. `build:windows` checks it in the exe.

## Replay

- A session writes `replay-*.dat` in the folder of the player: seed, loaded save, inputs and a state hash each second. The last five stay.
- All that the rules use must come from the seed, the save and `Input`. If the rules need more at the start, add it to `SessionHeader` and increase `SESSION_FORMAT`.
- After a hot reload the file ends. Make a commit before a test session: a replay without a commit, or from a changed tree, cannot name its rules.

## Private paths

- `rake package:*`, `rake app` and `app:release` stop if a binary or package has the home folder, the project folder or the user name of this computer.
  A user name with less than 5 characters counts only in a folder path of a user. The same is true in the JavaScript of Emscripten and in `package:web`,
  because its code has usual words as names, like `runner`.

## Save and settings

- Before the first release, change `Save` in `src/game/save.h` as you like. Before each release, `rake save:sample` keeps a sample in `src/game/saves`.
- To change `Save` after a release: copy the old type to `Save<n>`, increase `SAVE_VERSION`, and add its size and an upgrade procedure to `SAVE_STEPS`.
  Keep all old steps. `tests/test_shared.c` has an example with three versions.
- A test loads all samples. It fails if `Save` changed after its sample, or if an old version has no sample.
- The host writes when `Status.save_revision` changes. The old good file becomes the backup. A save from a newer version is never replaced.
- The view can change the settings, and the host applies and stores them. For a new key, set `Frame.capturing` and `Frame.capture`. The view does neither now.

## Pause

- Lost focus, a minimized window, a removed gamepad and a sleep of the computer set `ViewInput.interrupted`. The view pauses. `ACTION_MENU` pauses and continues.
- While `Frame.paused` is true, the game gets no ticks, and effects and music stop. The interface group continues.

## Audio

- `src/view/sounds.c` has no sound now. For each one, embed a file of `assets/sounds` in an array, and add its value to `Sound` in `sounds.h`. Make the table
  from one X list with lines like `X(SOUND_JUMP, JUMP)`, check it with `ENUM_LIST_IS_COMPLETE(SOUND_LIST, SOUND_COUNT)`, and return it with `slice_of(ByteFiles, SOUNDS)`.
- Call `frame_sound` at the event, and `frame_loop` in each frame. A loop fades out when the call stops. No check finds a sound that is never played.
- SDL is the device. miniaudio has no device and no threads: the SDL callback and the recorder both call `audio_render`.
- The audio callback holds the lock of the SDL stream. Use the `audio_*` procedures, not miniaudio, in the host.
- Do not allocate in the callback. A test counts the allocations.
- miniaudio reads WAV, FLAC and MP3, and OGG through `stb_vorbis.c`. Music that repeats is better in OGG, because MP3 can add silence at the ends.
  The format changes only the size of the file: `audio_decode` keeps each sound in memory as 32-bit stereo, about 23 MB for a minute.
- `stb_vorbis.c` uses `M_PI`, or else a less exact value of its own, and then OGG music has other bytes. So each system must define `M_PI`.
  Windows does this with `_USE_MATH_DEFINES`. `tests/test_audio.c` checks it.
- miniaudio also has a node graph for effects. Its repository has a reverb node in `extras/nodes/ma_reverb_node`. The template
  does not use them. Add a node only in `src/engine/audio`.
- The options of miniaudio change its structures. Set them only in `src/engine/audio/miniaudio.h`, which all files include.

## Crash reports

- `rake crash` shows the nearest symbol before the address. A name can be wrong for a procedure without a symbol.
- `guard_failed` and a signal handler write the report. In release builds a wrong index or an overflow is a trap instruction, so its report has a signal and no text.
- ASan has its own signal handler. `smoke:crash` therefore uses the release binary.
- macOS: the unwinder stops at a fault in a system function. `crash_unix.c` then follows the frame pointers.
- Release binaries on Linux and Windows have no names. The report has offsets, and `rake crash` finds the names.
- `rake smoke:windows` tests only assertions. Wine on Rosetta stops at each real fault and trap with "rosetta error". `rake windows:smoke` tests all
  four crashes, and needs a real Windows. CI runs it.
  Also some starts stop with "rosetta error". The task then tries again, at most three times.
- Only the main thread has a stack for the signal handler. An overflow on another thread gives no report.
- Do not put a path or the name of the player in a report or a log.

## Traps

- Rake removes `CPATH`, `C_INCLUDE_PATH` and `LIBRARY_PATH`. With them, Clang finds the Homebrew SDL, also with `-nostdlibinc`.
- A newer SDL of the system has functions that the pinned SDL does not have. `rake` does not find their use. `rake check` and the CI do.
- The tests use `strict_string_checks=1` for ASan. The game does not: Apple CoreGraphics gives a false report with it.
- The memory sanitizer sees all results of SDL as not initialized, because SDL is not built with it. It runs only the tests in `test:msan`.
- `tests/tsan.supp` ignores a lock order inside the system library `libdbus`. Do not add our own code to it.
- The thread sanitizer does not start in a usual container or on Rosetta. Use a real Linux, macOS, or `--security-opt seccomp=unconfined`.
- If Ubuntu has `gcc-16` without `g++-16`, Clang 22 and 23 stop with a warning about the GCC folder. Install `g++-16`.
- The Steam container has its own platform folder, `linux-x86_64-steam`. An SDL that Ubuntu built needs a newer glibc.
- `rake build:linux` uses the Steam Runtime 4 SDK, pinned by digest in `packaging/linux/Dockerfile`. On ARM computers it is emulated and slow.
- A missing entry in an array with `[NAME] = value` is zero, and the compiler says nothing. Use an X list with `ENUM_LIST_IS_COMPLETE`, or a test.
- `leaks` on the whole game reports leaks inside the frameworks of Apple. So `rake leaks` checks only the test programs.
- The static analyzer does not know `DEFER`. If a function in the same file fills the variable, it can report a leak that is not there. Release that memory by hand.
