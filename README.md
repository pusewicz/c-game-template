# C Game Template

A small, generic base for one game in strict C23 on SDL3. It is for 2D and 3D games alike, and it has no renderer: you build the one that
your game needs. It has a window, input, sound, settings, saves, hot reload, crash reports, replays, a bot, tests and packages for macOS, Windows,
Linux and the browser. There is no example game: the state is empty, the rules only count
ticks, and the window stays empty. "What to build next" tells where to start.

## Tools

- LLVM 23 or newer (Clang, clang-tidy, clang-format), Ninja, CMake and Ruby with Rake. macOS: `brew install llvm ninja cmake`.
  Ubuntu: `sudo packaging/ubuntu/setup.sh`. `LLVM_BIN` names another folder of LLVM.
- Docker for the Steam Runtime and Windows builds.
- Optional: another linker for development builds, [mold](https://github.com/rui314/mold) or lld of LLVM. `rake setup` shows a menu of the linkers that this
  computer has, and `rake linker` shows it again. `LINKER=mold`, `LINKER=lld` or `LINKER=system` wins over the answer. Release builds always use the linker
  of the system. macOS: `brew install mold`, 3.1 or newer, which is still in beta there. Ubuntu: `sudo apt install mold`.
- `rake setup` downloads the shader compiler Slang to `.tools`: 28 to 84 MB, and about 80 MB on the disk. A game without shaders can remove
  `rakelib/shaders.rake` and its names in `Rakefile`, `rakelib/generated.rake`, `rakelib/game.rake` and `rakelib/config.rake`.
- Node and Python 3 for the browser version. The first browser build downloads the pinned Emscripten to `.tools`, about 300 MB, and
  1.4 GB on the disk. `rake smoke:web` also needs Chrome.
- `.ruby-version` names Ruby 4.1. The Rake files also run on Ruby 3.3 and later. `bundle install` installs RuboCop for `rake check`; other tasks do not need it.
- Rake is the only interface. It writes `build/<platform>/<config>/build.ninja`, and Ninja compiles.
- `rake config` shows how the debug build is made: compiler, linker, SDL, flags and environment variables, and why each one was chosen.
  `rake config CONFIG=release` shows the release build, and `PLATFORM=web-wasm32` the one for the browser. The end of the output lists all names.

## Start a new game

1. Download the last [release](https://github.com/pusewicz/c-game-template/releases) into a new folder. Do not clone this repository: it has more files,
   which only the work on the template needs.

   ```
   mkdir my-game && cd my-game
   curl -fsSL https://github.com/pusewicz/c-game-template/releases/latest/download/c-game-template.tar.gz | tar -xz --strip-components 1
   ```

2. Run `rake game:new`. It asks for the names, writes `game.rb` and a `README.md` for the game, makes a Git repository with a first commit,
   and runs `rake setup`. The task then removes itself: the game owns all its files, and gets no updates from the template.
   Without a terminal, it reads `GAME_NAME`, `GAME_ID`, `GAME_TITLE` and `GAME_BUNDLE_ID`.

   Setup installs the pinned SDL in `.tools`. If the system has the same or a newer SDL3
   (macOS: `brew install sdl3 pkgconf`), setup does not build SDL, and development builds use the one of the system. The first release build,
   also for `rake record` and `rake playtest`, makes the pinned SDL. `SDL=pinned` always uses the pinned one. Setup also sets
   `core.hooksPath` of this repository to `.githooks`. Before each commit, the hook checks format, type names and layers of the staged files.
3. Answer the questions under "Design" in the new `README.md`, and make the repository on GitHub:
   `gh repo create my-game --private --source . --push`.
4. Run `rake game:check` until it finds nothing. In Claude Code, a hook runs it at the start of each session, and Claude offers to do the missing steps.
5. Run `rake game:todo`. It lists each part to replace, with file and line. Remove the `GAME:` comment when a part is done.
6. Build the parts of "What to build next".
7. Leave `rake run` open while you work: rules, view and sounds change at once. At the end, run `rake reference:update`.
8. Run `rake`, commit, and push.

### Questions before you start

- 2D or 3D?
- Which systems, and which oldest GPU?
- How long is one run, and why does a player start a second one?
- What must be deterministic, and on one computer or on all?
- What is the one special thing?
- What can be cut?

### Start with Claude Code

Open Claude Code in the folder that holds your projects, and paste this prompt. Claude asks for the names, and does steps 1 to 4.

```text
Start a new game from the template https://github.com/pusewicz/c-game-template.

1. Ask me for these, and wait for my answers:
   - the name of the game, the window title and the bundle id
   - the id: a short name in lowercase for the project folder and for the folder of the player. It must not change after a release
   - the owner and name of the new GitHub repository, and if it is private or public
   - 2D or 3D?
   - which systems, and which oldest GPU?
   - how long is one run, and why does a player start a second one?
   - what must be deterministic, and on one computer or on all?
   - what is the one special thing?
   - what can be cut?
2. Stop if a folder with the name of the id is already here. If not, download the last release into it, and do all later work there.
   Do not clone or fork the template:
   mkdir <id> && cd <id>
   curl -fsSL https://github.com/pusewicz/c-game-template/releases/latest/download/c-game-template.tar.gz | tar -xz --strip-components 1
3. Read CLAUDE.md and README.md fully, and obey CLAUDE.md. Make sure that the tools in "Tools" are installed. If one is missing,
   show me the command that installs it, and ask before you run it.
4. Run this with my answers. It writes game.rb and README.md, makes a Git repository with a first commit, and runs `rake setup`:
   GAME_NAME='<name>' GAME_ID=<id> GAME_TITLE='<window title>' GAME_BUNDLE_ID=<bundle id> rake game:new
5. Put my answers under "Design" in the new README.md. Keep LICENSE.
6. Run `rake game:check` and `rake`. Correct the causes until both pass. Do not remove a check or a warning.
7. Show me the changes, and ask before you commit. Then ask before you make the repository on GitHub and push:
   gh repo create <owner>/<name> --private --source . --push
   Use `--public` for a public one.
8. Show me the list of `rake game:todo`, and recommend which part to do first. The skill `add-renderer` has the steps for
   the renderer. Do not start on these parts.
   Tell me to open a new Claude Code session in the new folder, because its hooks and skills load only there.
```

## What to build next

The template makes no choice for these parts. A usual order:

1. **Rules.** Put what changes in `GameState` in `src/game/state.h`, change it in `game_step`, and add it to `game_hash`. Say in `game_is_valid` what
   must always be true, and let the bot in `bot.c` play one run. Replace the placeholder in `Save` with what a player keeps.
   Without a renderer, tests, `rake playtest` and `rake record` already prove the rules.
2. **Renderer.** Put it in a new folder `src/renderer`. SDL_GPU is in the pinned SDL and is a good start for 2D and 3D: Metal on macOS, Vulkan on
   Linux and Windows. The skill `add-renderer` in `.claude/skills` has the steps, also for shaders and for pictures in the checks.
   - 2D: one pass for sprites with an atlas, a fixed canvas size, and a scale in whole steps for pixel art.
   - 3D: a camera, a depth buffer, meshes and materials. `base/math.h` has matrices and quaternions.
3. **Shaders.** Put `<name>.vert.slang` and `<name>.frag.slang` in `src/renderer/shaders`. Each build makes them for Metal, Vulkan and WebGPU with the
   pinned [Slang](https://shader-slang.org). Embed the result with `#embed`.
4. **Text.** Draw letters from an atlas. `engine/font/stb_truetype.h` makes one from a font, and `tests/test_font.c` shows how. Start with one language.
5. **Sounds.** Put WAV files, and OGG files for music, in `assets/sounds`. The skill `add-content` in `.claude/skills` shows the code for the first one.
6. **Menu.** Escape only pauses now. The host can already change volumes, full screen, keys and buttons, and quit. Only the pages are missing.
7. **Pictures in the checks.** Let `-record` also save a picture, and compare it in `rake reference:check`.

## Default keys and buttons

The rules get all of these as `Input`. The empty game uses only the pause.

| | Keyboard | Gamepad |
|---|---|---|
| Move | WASD or arrow keys | left stick or D-pad |
| Primary | Space or Enter | bottom button |
| Pause | Escape | Start |

Volumes, full screen, keys and buttons are in `settings.txt`.

## Structure

| Folder | Content |
|---|---|
| `game.rb` | name, window title, bundle id, version, reference scenes and speed limits. `Game.configure` checks the names and the version |
| `src/base` | the small runtime: number types, guards, arena, slices, variants, ids, cleanup, hash, vectors and math with equal results on all systems |
| `src/game` | rules, state, save, bot and random numbers. A fixed step of 1/60 s and a seed. The same input gives the same game |
| `src/view` | makes the pause. Here the state becomes sounds and loops. Later also into the data for your renderer |
| `assets` | the icon, a placeholder. Your sounds and pictures go here |
| `references` | hashes of the states and the sound of the bot games, and pictures if the game makes them. `rake reference:check` compares them |
| `src/shared` | the types between all parts: input, settings, frame, module API |
| `src/module` | exports game and view as one library for hot reload |
| `src/host` | the main program. It owns the memory, the settings file and the save file, and connects everything |
| `src/engine` | `platform`, `audio`, `storage`, `diagnostics`, `hot_reload`, `recorder` |
| `tests`, `fuzz`, `doctor` | test programs, fuzz targets, and planted bugs that prove that the tools work. A game does not get `doctor` and `tests/rake` |
| `vendor` | the unchanged sources of miniaudio, stb, Handmade Math and the client of Tracy |
| `tools`, `packaging`, `rakelib` | small tools for checks, package files, Rake tasks |
| `.claude`, `.githooks` | skills, a setup hook and a check of C edits for Claude Code, and the commit hook |

A game can change each file, also the build. Most games start with `game.rb`, `README.md`, `references`, `assets`, `src/game`, `src/view`, their own renderer and the tests of game
and view. `rake -T` lists all tasks.

## Checks

- `rake`: lint, tests with ASan and UBSan, and a debug build. `rake check` is the full gate.
- `rake test:compiler COMPILER=gcc-16`: build and test with another C23 compiler. The bot games must be equal to the references.
- CI (`ci.yml` and `template.yml` in `.github/workflows`) is for macOS, Linux (x86-64 and ARM) and Windows, with Clang 21, 22 and 23, GCC 15 and 16, Apple Clang,
  and MinGW builds with Clang and GCC. MSVC was not tried.
- `rake test:web`: the tests as WebAssembly in Node. The bot games must be equal to the references. `rake smoke:web` runs the page in Chrome. CI does both.

## Debugger

`rake debug` opens the game in LLDB. Type `breakpoint set --name game_step`, and then `run`. On macOS it is the LLDB of Xcode, on Linux the one of LLVM.
`ARGS` gives options to the game: `rake debug ARGS="-bot -seed:7"`.

## Profilers

Tracy shows the scopes that you mark, while the game runs. Instruments needs no marks and shows each procedure, also the ones of the system.

### Tracy

`rake run:profile` runs an optimized build with [Tracy](https://github.com/wolfpld/tracy), on macOS and Linux. Hot reload works as in `rake run`.

1. Install the viewer. macOS: `brew install tracy`. Its version must be the one that `rake run:profile` prints. Other versions are on the page of the
   releases of Tracy.
2. Run `rake run:profile`, open the viewer with `tracy`, and connect to `127.0.0.1`.
3. Add `PROFILE_ZONE("Name");` from `base/profile.h` at the start of each scope that you want to measure.

On macOS, Tracy shows the zones and the frames, but it has no automatic samples. Other builds do not contain Tracy.

### Instruments

`rake instruments` records the optimized game on macOS, and opens the trace with procedures and source lines. It needs Xcode, not only its command line tools.
End the game or press Ctrl-C to stop, or set the time: `rake instruments SECONDS=10 ARGS="-bot -seed:7"`.
`TEMPLATE="Metal System Trace"` or another name from `xcrun xctrace list templates` measures something else.

## Files of the player

The folder is `~/Library/Application Support/<id>` on macOS, `~/.local/share/<id>` on Linux and `%APPDATA%\<id>` on Windows.
In a browser, it is the database `/libsdl/<id>` in the IndexedDB of the web site. The player loses it with the data of the site.

- `settings.txt`: a wrong value gets its default.
- `save.dat`: `save.dat.backup` is the last good file before it.
- `log.txt` and three older logs.
- `crash.txt`: the last crash. The next start renames it to `crash.1.txt`. `rake crash REPORT=crash.txt` adds the names of the procedures.
  Keep the folder `build` of each release for this.

- `replay-*.dat`: the last five sessions, with the seed, the save and the actions, but no typed text. `crash.txt` names its file.
  `rake replay FILE=<file>` plays one again.

Nothing goes over the network.

## Release

- macOS: `rake app` makes a local signature. macOS blocks such a download. `rake app:release` signs, notarizes and packs the app. Set
  `SIGN_IDENTITY` to your Developer ID certificate, and `NOTARY_PROFILE` to a profile of `xcrun notarytool store-credentials`.
- Windows: `rake package:windows`. Without a code certificate, Windows shows a warning for a download.
- Linux: `rake package:linux` builds in the Steam Runtime 4 SDK, and the binary needs glibc 2.38 or later. In Steamworks, select
  "Steam Linux Runtime 4.0" under Installation, Linux Runtime. The default for native games is an older runtime. The runtime
  does not help a download outside Steam.
- Browser: `rake package:web` makes a ZIP file with `index.html` at the top, which itch.io accepts. Each usual web server works:
  there are no threads, so the server needs no special headers. It must send `.wasm` files as `application/wasm` for the fastest start.

## Limits

- There is no renderer, no menu and no text. "What to build next" tells how to start.
- SDL_GPU does not work in the browser version: SDL 3.4 has no WebGPU driver. SDL 3.6 plans one, as an experiment, with shaders in WGSL.
  Until then, a renderer for the browser must use WebGL 2 or WebGPU directly.
- The browser version was tested only in Chrome. It has no threads and no hot reload.
- There is no console version. `src/shared`, `src/game` and `src/view` compile for bare ARM64 without a system, so that
  another host can use them.

## License

The template has the zlib license, in `LICENSE`. You can use it for commercial and closed games, and a released game does not
need to name it. Keep `LICENSE` in the source of your game: it covers the parts that come from the template, not your own work.

miniaudio (public domain or MIT-0), stb (public domain or MIT), Handmade Math (public domain) and Tracy (BSD, only in profile
builds) are in `vendor`, with their licenses. The repository does not contain SDL (zlib):
`rake setup` downloads it, and the shader compiler Slang (Apache 2.0 with the LLVM exception), which is not a part of the game.
