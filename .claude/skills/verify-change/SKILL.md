---
name: verify-change
description: Proves that a change in this game works and breaks nothing else. Use after each change of rules, view, sound, engine or assets, before you say that it is done.
---

# Verify a change

1. Before the change, save the old result: `rake record SEED=7 SECONDS=4 OUT=build/before`. Choose a seed and a time that show the change. It saves
   `sound.wav` and prints the state hash.
2. Make the change. Run the same command with `OUT=build/after`.
3. Compare the two hashes, and `cmp build/before/sound.wav build/after/sound.wav`. The same seed and time give the same bytes, so each
   difference comes from the change.
4. Look at the diff for comments that you added, and remove them. Only `GAME:` and `TODO-UPDATE-COMMENT:` may stay.
5. Run `rake`, and `rake check` before a release or after a change of the engine. Then run `rake playtest SEEDS=500`: the bot must finish each game with a valid state.
6. Run `rake reference:check`. It compares the scenes of `game.rb` with `references`, and names each difference.
7. For the engine or the window, also run `rake smoke`, and `rake smoke:linux` and `rake smoke:windows` if Docker runs.
8. For the host, the engine or the math, also run `rake test:web smoke:web`. The browser has 32-bit pointers, and it calls the frames itself.

## If a reference is different

- You expected no difference: find the cause. Do not update the references.
- You expected it: tell the owner what changed and why. Run
  `rake reference:update` only when the owner agrees, and tell them that the references belong in the same commit.
- A changed `state` line means that the rules changed. A change of the view alone must not do this.

## What this does not prove

The bot does not use the pause, a real gamepad, the window or the sound device. Say so if the change is there.
Sound can be compared, but only a person can say that it sounds good.
No check looks at a picture, because the template has no renderer. Add one when the game draws.
