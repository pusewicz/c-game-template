# Work on the template

These rules are only for the repository of the template. A game never gets this file.

- A game starts from a release, not from a clone. `.gitattributes` lists the files that a release does not have: each line with `export-ignore`.
  The ZIP files of GitHub also leave them out.
- A release keeps the tests and fuzz targets of all code that a game runs. It leaves out only what proves our tools: `doctor`, `rakelib/template*.rake`
  and the workflows `template.yml` and `release.yml`.
- A file that a game gets must not name a task that only the template has. `rake test:new_game` checks this. Put such text here.
- `rake test:new_game` makes a release from the working tree, and starts a game in `build/template/trial`. `rake template:try` also runs the checks of this game.
- `rake game:new` works only in a release. It writes the names, removes `rakelib/new_game.rake`, makes the first commit and runs `rake setup`.
- `rake template:package` makes the archive of the last commit. To publish a release, push a tag like `v1.0.0`: `release.yml` tests the
  archive and adds it. Only the owner decides about a release.
- `rake doctor` proves that the sanitizers and warnings find planted bugs on this computer. `rake check` runs it too.
- `rakelib/template_proofs.rake` proves that our checks refuse bad code. Each new lint rule needs a proof there. `rake test` runs them.
- A new variable in a Rake file needs an entry in `rakelib/config.rake`, and one for a single task in `TASK_VARIABLES`. `rake test:config` checks this.
- `rake test:game_config` proves the rules of `Game.configure`. `rake game:new` uses the same rules.
