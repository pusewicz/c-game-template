#pragma once

#include "base/bytes.h"
#include "shared/settings.h"

enum {
  SETTINGS_ENTRY_COUNT = VOLUME_COUNT + 1 + 2 * ACTION_COUNT,
  SETTINGS_TEXT_SIZE = SETTINGS_ENTRY_COUNT * 64,
};

typedef enum EntryKind {
  ENTRY_NUMBER,
  ENTRY_SWITCH,
} EntryKind;

typedef struct {
  int limit;
  int *value;
} NumberEntry;

typedef struct {
  char name[32];
  EntryKind kind;
  union {
    NumberEntry number;
    bool *flag;
  } as;
} SettingsEntry;

typedef struct {
  SettingsEntry entries[SETTINGS_ENTRY_COUNT];
} SettingsEntries;

[[nodiscard]] SettingsEntries settings_entries(Settings *settings);
void settings_format(Settings const *settings, char text[SETTINGS_TEXT_SIZE]);
[[nodiscard]] Settings settings_parse(Bytes text);
