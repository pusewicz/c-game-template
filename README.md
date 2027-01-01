# C Game Template

A small base for one game in strict C23 on SDL3. It has a window, pixel art, sound, a menu, settings, saves, two languages, hot
reload, crash reports, a bot, tests and packages for macOS, Windows and Linux. The example is a square that moves in an empty room and beeps.

## Tools

- LLVM 23 or newer (Clang, clang-tidy, clang-format), Ninja, CMake and Ruby with Rake. macOS: `brew install llvm ninja cmake`.
  Ubuntu: `sudo packaging/ubuntu/setup.sh`. `LLVM_BIN` names another folder of LLVM.
- `ffmpeg` for `rake record`. Docker for the Steam Runtime and Windows builds.
- `.ruby-version` names Ruby 4.1. The Rake files also run on Ruby 3.3 and later. `bundle install` installs RuboCop for `rake check`; other tasks do not need it.
- Rake is the only interface. It writes `build/<platform>/<config>/build.ninja`, and Ninja compiles.

## Start a new game

1. Clone this repository, and keep it as the remote `template`:

   ```
   git clone -o template https://github.com/pusewicz/c-game-template.git my-game
   cd my-game
   git remote add origin <address of the new, empty repository>
   ```

2. Install the pinned SDL, miniaudio and shader compiler in `.tools`: `rake setup`. If the system has the same or a newer SDL3
   (macOS: `brew install sdl3 pkgconf`), setup does not build SDL, and development builds use the one of the system. The first release build,
   also for `rake shot` and `rake playtest`, makes the pinned SDL. `SDL=pinned` always uses the pinned one. Setup also sets
   `core.hooksPath` of this repository to `.githooks`. Before each commit, the hook checks format, type names and layers of the staged files.
3. Answer the questions below, and write a new `README.md`.
4. Run `rake game:check` until it finds nothing. In Claude Code, a hook runs it at the start of each session, and Claude offers to do the missing steps.
5. Run `rake game:todo`. It lists each part to replace, with file and line. Remove the `GAME:` comment when a part is done.
6. Leave `rake run` open while you work: rules, picture and assets change at once. At the end, run `rake reference:update`, and look at the pictures in `references`.
7. Run `rake`, commit, and push: `git push -u origin main`

Do not use the GitHub button "Use this template". It drops the common history, and then updates cannot merge.

### Questions before you start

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
   - which systems, and which oldest GPU?
   - how long is one run, and why does a player start a second one?
   - what must be deterministic, and on one computer or on all?
   - what is the one special thing?
   - what can be cut?
2. Stop if a folder with the name of the id is already here. If not, clone with the full history, and do all later work in the new folder:
   git clone -o template https://github.com/pusewicz/c-game-template.git <id>
   cd <id>
   git remote add origin <address>
   Do not use the GitHub button "Use this template" and do not make a fork: updates from the template need this history and this remote.
3. Read CLAUDE.md and README.md fully, and obey CLAUDE.md. Make sure that the tools in "Tools" are installed. If one is missing,
   show me the command that installs it, and ask before you run it.
4. Run `rake setup`.
5. Put the names in game.rb, and remove the `GAME:` comment above them. Keep the version.
6. Replace README.md with one for the game: its name as the title, my answers as the design, and the commands to set up, run, check and
   update from the template. Keep LICENSE.
7. Run `rake game:check` and `rake`. Correct the causes until both pass. Do not remove a check or a warning.
8. Show me the changes. Ask before you commit, and ask before you run `git push -u origin main`.
9. Show me the list of `rake game:todo`, and recommend which part to do first. Do not start on these parts.
   Tell me to open a new Claude Code session in the new folder, because its hooks and skills load only there.
```

## Play

| | Keyboard | Gamepad |
|---|---|---|
| Move | WASD or arrow keys | left stick or D-pad |
| Beep, select in the menu | Space or Enter | bottom button |
| Menu | Escape | Start |

The menu changes the volumes, full screen, the language, and the keys and buttons.

## Structure

| Folder | Content |
|---|---|
| `game.rb` | name, window title, bundle id, version, reference scenes and speed limits |
| `src/base` | the small runtime: number types, guards, arena, slices, variants, ids, cleanup, hash, vectors and math with equal results on all systems |
| `src/game` | rules, state, save, bot and random numbers. A fixed step of 1/60 s and a seed. The same input gives the same game |
| `src/view` | turns the state into sprites, sounds and loops. It also has the menu and the texts |
| `src/passes` | the drawing passes of the game and their shaders. The example has one pass for sprites |
| `src/shared/picture.h` | the picture size, and the data that the view gives to the passes |
| `assets` | atlas with the font, sound and icon. `rake assets:draw` makes them with `assets/draw.rb`. If you draw them by hand, delete `draw.rb` and `truetype.rb`, because the script writes over them |
| `references` | pictures and hashes of the bot games. `rake reference:check` compares them |
| `src/shared` | the types between all parts: input, settings, frame, module API |
| `src/module` | exports game and view as one library for hot reload |
| `src/host` | the main program. It owns the memory, the settings file and the save file, and connects everything |
| `src/engine` | `platform`, `renderer`, `audio`, `storage`, `diagnostics`, `hot_reload`, `recorder` |
| `tests`, `fuzz`, `doctor` | test programs, fuzz targets, and planted bugs that prove that the tools work |
| `tools`, `packaging`, `rakelib` | small tools for checks, package files, Rake tasks |
| `.claude`, `.githooks` | skills, a setup hook and a check of C edits for Claude Code, and the commit hook |

A usual game changes only `game.rb`, `README.md`, `references`, `assets`, `src/game`, `src/view`, `src/passes`, `src/shared/picture.h` and the tests of game and view. `rake -T` lists all tasks.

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
version of `game.rb`, `README.md`, `references`, `assets`, `src/game`, `src/view`, `src/passes`, `src/shared/picture.h` and the tests of game and view. If you and the template changed the same other file, it
stops and lists the file. If the tests fail after the merge, the types in `src/shared` or the renderer base changed: adapt your game.

If you use only `git merge template/main`, Git also merges changes of the example into your game.

## Limits

- There is no browser version. SDL 3.4 has no WebGPU driver. The host and the engine are separate from the game, so that
  a browser version can come with SDL 3.6.
- There is no console version. `src/shared`, `src/game` and `src/view` compile for bare ARM64 without a system, so that
  another host can use them.
- Windows and Linux need a Vulkan 1.1 driver. There are no Direct3D shaders.

## License

The template has the zlib license, in `LICENSE`. You can use it for commercial and closed games, and a released game does not
need to name it. Keep `LICENSE` in the source of your game: it covers the parts that come from the template, not your own work.

The font `assets/fonts/monogram-extended.ttf` is [monogram](https://datagoblin.itch.io/monogram) 1.1.0 by datagoblin (Vinicius Menezio). It is
CC0: you can use it for all purposes, and you need not name it.

The repository does not contain SDL (zlib), miniaudio (public domain or MIT-0) or Slang. `rake setup` downloads them.
