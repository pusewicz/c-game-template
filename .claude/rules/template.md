# Work on the template

These rules are only for the repository of the template. A game never gets this file.

- A game starts from a release, not from a clone. `.gitattributes` lists the files that a release does not have: each line with `export-ignore`.
  The ZIP files of GitHub also leave them out.
- A release keeps the tests and fuzz targets of all code that a game runs. It leaves out only what proves our tools: `doctor`, `tests/rake`,
  `rakelib/template*.rake` and the workflows `template.yml` and `release.yml`.
- A file that a game gets must not name a task that only the template has. `tests/rake/test_new_game.rb` checks this. Put such text here.
- The tests of the Rake files are in `tests/rake`, with Minitest. `rake test:rake` runs them, also as a part of `rake` and
  `rake check`. On Ubuntu they need the package `ruby-minitest`. `ONLY=layers` runs only the tests with this part in their name, and `ruby tests/rake/test_lint.rb` runs one file. Do not put tests in a Rake file.
- `tests/rake/test_new_game.rb` starts games from a release of the working tree. `rake template:try` does this in `build/template/trial`, and also runs the checks of the game.
- `rake setup` is the only command to start with. In a release without names, `rakelib/new_game.rake` adds `game:new` to it: this task writes the names, removes
  that file, and makes the first commit. So a started game has no code for the start. Without a terminal, it reads the names from `GAME_NAME` and `GAME_BUNDLE_ID`.
- The hook `check-setup` says only that `rake setup` must run, and nothing if the setup is complete. Put advice in the output of `rake setup`, not in the hook.
- `rake template:package` makes the archive of the last commit. To publish a release, push a tag like `v1.0.0`: `release.yml` tests the
  archive and adds it. Only the owner decides about a release.
- `rake doctor` proves that the sanitizers and warnings find planted bugs on this computer. `rake check` runs it too.
- Each new lint rule needs a test in `tests/rake`, which proves that the rule refuses bad code.
- A new variable in a Rake file needs an entry in `rakelib/config.rake`, and one for a single task in `TASK_VARIABLES` in `tests/rake/test_config.rb`.
