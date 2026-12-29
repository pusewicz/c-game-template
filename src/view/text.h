#pragma once

#include "base/types.h"
#include "shared/settings.h"

enum {
  PROMPT_MARK = '@'
};

// GAME: replace Count and Hint with your texts, and choose the languages. The other texts are for
// the menu.
#define TEXT_LIST(X)                                                                               \
  X(COUNTER, "Count %d", "Zähler %d")                                                              \
  X(HINT, "Press @ to beep", "Drücke @ für einen Ton")                                             \
  X(PAUSED, "PAUSED", "PAUSE")                                                                     \
  X(CONTINUE, "Continue", "Weiter")                                                                \
  X(SETTINGS, "Settings", "Einstellungen")                                                         \
  X(CONTROLS, "Controls", "Steuerung")                                                             \
  X(QUIT, "Quit", "Beenden")                                                                       \
  X(BACK, "Back", "Zurück")                                                                        \
  X(VOLUME_MASTER, "Volume", "Lautstärke")                                                         \
  X(VOLUME_EFFECTS, "Effects", "Effekte")                                                          \
  X(VOLUME_MUSIC, "Music", "Musik")                                                                \
  X(VOLUME_INTERFACE, "Interface", "Menütöne")                                                     \
  X(FULL_SCREEN, "Full screen", "Vollbild")                                                        \
  X(LANGUAGE, "Language", "Sprache")                                                               \
  X(LANGUAGE_NAME, "English", "Deutsch")                                                           \
  X(ON, "On", "An")                                                                                \
  X(OFF, "Off", "Aus")                                                                             \
  X(ACTION_UP, "Up", "Hoch")                                                                       \
  X(ACTION_DOWN, "Down", "Runter")                                                                 \
  X(ACTION_LEFT, "Left", "Links")                                                                  \
  X(ACTION_RIGHT, "Right", "Rechts")                                                               \
  X(ACTION_PRIMARY, "Confirm", "Bestätigen")                                                       \
  X(ACTION_MENU, "Menu", "Menü")                                                                   \
  X(PRESS_NEW, "Press...", "Drücken...")                                                           \
  X(RESET_CONTROLS, "Reset all", "Zurücksetzen")

#define TEXT_VALUE(name, ...) TEXT_##name,

typedef enum Text {
  TEXT_LIST(TEXT_VALUE) TEXT_COUNT
} Text;

[[nodiscard]] char const *text_get(Language language, Text text);
void text_with_number(usize size, char buffer[], char const *text, u32 number);
