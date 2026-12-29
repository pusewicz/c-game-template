#pragma once

#include "base/bytes.h"
#include "shared/settings.h"

enum {
  SETTINGS_ENTRY_COUNT = VOLUME_COUNT + 2 + 2 * ACTION_COUNT,
  SETTINGS_TEXT_SIZE = SETTINGS_ENTRY_COUNT * 64,
};

typedef enum Entry_Kind {
  ENTRY_NUMBER,
  ENTRY_SWITCH,
  ENTRY_LANGUAGE,
} Entry_Kind;

typedef struct {
  int limit;
  int *value;
} Number_Entry;

typedef struct {
  char name[32];
  Entry_Kind kind;
  union {
    Number_Entry number;
    bool *flag;
    Language *language;
  } as;
} Settings_Entry;

typedef struct {
  Settings_Entry entries[SETTINGS_ENTRY_COUNT];
} Settings_Entries;

[[nodiscard]] Settings_Entries settings_entries(Settings *settings);
void settings_format(Settings const *settings, char text[SETTINGS_TEXT_SIZE]);
[[nodiscard]] Settings settings_parse(Bytes text);
