---
name: add-content
description: Lists the files that change together for a new sound, loop, action, button or setting in this game. Use before you add or rename one of them.
---

# Add content

`rake` finds each missing part marked "found by". Prove the result with the skill `verify-change`.

## Sound or loop

1. Add a WAV file in `assets/sounds`, or an OGG file for music.
2. Add a value in `src/view/sounds.h`, and an `#embed` and a line of `SOUND_LIST` in `sounds.c`. A missing file or line is found by the compiler.
   The template has no sound, so `sounds.c` has no list. For the first sound, write it like this:

   ```c
   #include "view/sounds.h"

   #include "base/enum_list.h"
   #include "base/types.h"

   static u8 const JUMP[] = {
   #embed "sounds/jump.wav"
   };

   #define SOUND_LIST(X) X(SOUND_JUMP, JUMP)
   #define SOUND_FILE(sound, file) [sound] = {.count = sizeof(file), .data = (file)},

   ENUM_LIST_IS_COMPLETE(SOUND_LIST, SOUND_COUNT);

   static Bytes const SOUNDS[SOUND_COUNT] = {SOUND_LIST(SOUND_FILE)};

   ByteFiles sound_files(void) {
     return slice_of(ByteFiles, SOUNDS);
   }
   ```

3. Call `frame_sound` at the event, or `frame_loop` in each frame with its own `LoopID`. A loop fades out when the call stops. The argument `group` selects
   effects, music or interface. No check finds a sound that is never played.

## Action, key or button

1. `src/shared/input.h`: add it in `Action`.
2. `src/engine/platform/bindings.c`: a line of `BINDING_LIST` with the default key and button. A missing line is found by the compiler, and
   a key that is used two times by a test.
3. `src/host/settings.c`: its name in `action_name`. A missing name is found by the compiler.
4. `src/game`: use it in the rules.

The type `Input` changes, so stop `rake run` and start it again.

## Setting

1. `src/shared/settings.h`: the field and its default.
2. `src/host/settings.c`: a line in `settings_entries`, with the limit. A missing line is found by a test.
3. `src/host/app.c`: apply it in `app_apply_settings`, if the engine needs it.

## Picture, text, menu or shader

The template has none of them. The skill `add-renderer` helps with the renderer and the shaders. Text and a menu come after it. When the game has its own, describe here which files change together.

## Marks

A comment that starts with `GAME:` marks a part that a new game replaces. When you replace the part, tell the person that the mark can go. Do not add marks.
