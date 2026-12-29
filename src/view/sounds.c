#include "view/sounds.h"

#include "base/enum_list.h"
#include "base/types.h"

static u8 const BEEP[] = {
#embed "sounds/beep.wav"
};

#define SOUND_LIST(X) X(SOUND_BEEP, BEEP)
#define SOUND_FILE(sound, file) [sound] = {.count = sizeof(file), .data = (file)},

ENUM_LIST_IS_COMPLETE(SOUND_LIST, SOUND_COUNT);

static Bytes const SOUNDS[SOUND_COUNT] = {SOUND_LIST(SOUND_FILE)};

Byte_Files sound_files(void) {
  return slice_of(Byte_Files, SOUNDS);
}
