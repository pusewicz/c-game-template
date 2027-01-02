# C Game Template

A small, generic base for one game in strict C23 on SDL3. It is for 2D and 3D games alike, and it has no renderer: you build the one that
your game needs. It has a window, input, sound, settings, saves, hot reload, crash reports, replays, a bot, tests and packages for macOS, Windows
and Linux. There is no example game: the state is empty, the rules only count
ticks, and the window stays empty. "What to build next" tells where to start.

## Tools

- LLVM 23 or newer (Clang, clang-tidy, clang-format), Ninja, CMake and Ruby with Rake. macOS: `brew install llvm ninja cmake`.
  Ubuntu: `sudo packaging/ubuntu/setup.sh`. `LLVM_BIN` names another folder of LLVM.
- Docker for the Steam Runtime and Windows builds.
- `.ruby-version` names Ruby 4.1. The Rake files also run on Ruby 3.3 and later. `bundle install` installs RuboCop for `rake check`; other tasks do not need it.
- Rake is the only interface. It writes `build/<platform>/<config>/build.ninja`, and Ninja compiles.

## Start a new game

1. Clone this repository, and keep it as the remote `template`:

   ```
   git clone -o template https://github.com/pusewicz/c-game-template.git my-game
   cd my-game
   ```

2. Run `rake game:new`. It asks for the names and the address of the new, empty repository. Then it writes `game.rb` and a `README.md` for the game,
   adds `origin`, and runs `rake setup`. Without a terminal, it reads `GAME_NAME`, `GAME_ID`, `GAME_TITLE`, `GAME_BUNDLE_ID` and `GAME_ORIGIN`.

   Setup installs the pinned SDL and miniaudio in `.tools`. If the system has the same or a newer SDL3
   (macOS: `brew install sdl3 pkgconf`), setup does not build SDL, and development builds use the one of the system. The first release build,
   also for `rake record` and `rake playtest`, makes the pinned SDL. `SDL=pinned` always uses the pinned one. Setup also sets
   `core.hooksPath` of this repository to `.githooks`. Before each commit, the hook checks format, type names and layers of the staged files.
3. Answer the questions under "Design" in the new `README.md`.
4. Run `rake game:check` until it finds nothing. In Claude Code, a hook runs it at the start of each session, and Claude offers to do the missing steps.
5. Run `rake game:todo`. It lists each part to replace, with file and line. Remove the `GAME:` comment when a part is done.
6. Build the parts of "What to build next".
7. Leave `rake run` open while you work: rules, view and sounds change at once. At the end, run `rake reference:update`.
8. Run `rake`, commit, and push: `git push -u origin main`

Do not use the GitHub button "Use this template". It drops the common history, and then updates cannot merge.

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
   - the address of the new, empty Git repository. If I have none, offer to make one with `gh`, and ask if it is private or public
   - 2D or 3D?
   - which systems, and which oldest GPU?
   - how long is one run, and why does a player start a second one?
   - what must be deterministic, and on one computer or on all?
   - what is the one special thing?
   - what can be cut?
2. Stop if a folder with the name of the id is already here. If not, clone with the full history, and do all later work in the new folder:
   git clone -o template https://github.com/pusewicz/c-game-template.git <id>
   cd <id>
   Do not use the GitHub button "Use this template" and do not make a fork: updates from the template need this history and this remote.
3. Read CLAUDE.md and README.md fully, and obey CLAUDE.md. Make sure that the tools in "Tools" are installed. If one is missing,
   show me the command that installs it, and ask before you run it.
4. Run this with my answers. It writes game.rb and README.md, adds `origin` and runs `rake setup`:
   GAME_NAME='<name>' GAME_ID=<id> GAME_TITLE='<window title>' GAME_BUNDLE_ID=<bundle id> GAME_ORIGIN=<address> rake game:new
5. Put my answers under "Design" in the new README.md. Keep LICENSE.
6. Run `rake game:check` and `rake`. Correct the causes until both pass. Do not remove a check or a warning.
7. Show me the changes. Ask before you commit, and ask before you run `git push -u origin main`.
8. Show me the list of `rake game:todo`, and recommend which part to do first. The skill `add-renderer` has the steps for
   the renderer. Do not start on these parts.
   Tell me to open a new Claude Code session in the new folder, because its hooks and skills load only there.
```

## What to build next

The template makes no choice for these parts. A usual order:

1. **Rules.** Put what changes in `Game_State` in `src/game/state.h`, change it in `game_step`, and add it to `game_hash`. Say in `game_is_valid` what
   must always be true, and let the bot in `bot.c` play one run. Replace the placeholder in `Save` with what a player keeps.
   Without a renderer, tests, `rake playtest` and `rake record` already prove the rules.
2. **Renderer.** Put it in a new folder `src/renderer`. SDL_GPU is in the pinned SDL and is a good start for 2D and 3D: Metal on macOS, Vulkan on
   Linux and Windows. The skill `add-renderer` in `.claude/skills` has the steps, also for shaders and for pictures in the checks.
   - 2D: one pass for sprites with an atlas, a fixed canvas size, and a scale in whole steps for pixel art.
   - 3D: a camera, a depth buffer, meshes and materials. Add matrices to `src/base` when you need them.
3. **Shaders.** The same skill brings back a pinned shader compiler. Embed its result with `#embed`.
4. **Text.** Draw letters from an atlas. Start with one language.
5. **Sounds.** Put WAV files in `assets/sounds`. The skill `add-content` in `.claude/skills` shows the code for the first one.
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
| `game.rb` | name, window title, bundle id, version, reference scenes and speed limits |
| `src/base` | the small runtime: number types, guards, arena, slices, variants, ids, cleanup, hash, vectors and math with equal results on all systems |
| `src/game` | rules, state, save, bot and random numbers. A fixed step of 1/60 s and a seed. The same input gives the same game |
| `src/view` | makes the pause. Here the state becomes sounds and loops. Later also into the data for your renderer |
| `assets` | the icon, a placeholder. Your sounds and pictures go here |
| `references` | hashes of the states and the sound of the bot games. `rake reference:check` compares them |
| `src/shared` | the types between all parts: input, settings, frame, module API |
| `src/module` | exports game and view as one library for hot reload |
| `src/host` | the main program. It owns the memory, the settings file and the save file, and connects everything |
| `src/engine` | `platform`, `audio`, `storage`, `diagnostics`, `hot_reload`, `recorder` |
| `tests`, `fuzz`, `doctor` | test programs, fuzz targets, and planted bugs that prove that the tools work |
| `tools`, `packaging`, `rakelib` | small tools for checks, package files, Rake tasks |
| `.claude`, `.githooks` | skills, a setup hook and a check of C edits for Claude Code, and the commit hook |

A usual game changes only `game.rb`, `README.md`, `references`, `assets`, `src/game`, `src/view`, its own renderer and the tests of game and view. `rake -T` lists all tasks.

## Checks

- `rake`: lint, tests with ASan and UBSan, and a debug build. `rake check` is the full gate.
- `rake test:compiler COMPILER=gcc-16`: build and test with another C23 compiler. The bot games must be equal to the references.
- CI (`.github/workflows/ci.yml`) is for macOS, Linux (x86-64 and ARM) and Windows, with Clang 21, 22 and 23, GCC 15 and 16, Apple Clang,
  and MinGW builds with Clang and GCC. MSVC was not tried.

## Files of the player

The folder is `~/Library/Application Support/<id>` on macOS, `~/.local/share/<id>` on Linux and `%APPDATA%\<id>` on Windows.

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

## Update from the template

```
rake template:check
rake template:update
```

`template:update` needs a clean tree. It fetches the template, merges `template/main` and runs the tests. It always keeps your
version of `game.rb`, `README.md`, `references`, `assets`, `src/game`, `src/view` and the tests of game and view. If you and the template changed the same other file, it
stops and lists the file. If the tests fail after the merge, the types in `src/shared` changed: adapt your game.

If you use only `git merge template/main`, Git also merges changes of the empty game into yours.

## Limits

- There is no renderer, no menu and no text. "What to build next" tells how to start.
- There is no browser version. SDL 3.4 has no WebGPU driver. The host and the engine are separate from the game, so that
  a browser version can come with SDL 3.6.
- There is no console version. `src/shared`, `src/game` and `src/view` compile for bare ARM64 without a system, so that
  another host can use them.

## License

The template has the zlib license, in `LICENSE`. You can use it for commercial and closed games, and a released game does not
need to name it. Keep `LICENSE` in the source of your game: it covers the parts that come from the template, not your own work.

The repository does not contain SDL (zlib), or miniaudio (public domain or MIT-0). `rake setup` downloads them.
