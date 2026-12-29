#include "host/settings.h"

#include <SDL3/SDL.h>

#include "base/types.h"
#include "base/variant.h"
#include "engine/platform/platform.h"

static char const *volume_name(Volume volume) {
  switch (volume) {
  case VOLUME_MASTER:
    return "Master";
  case VOLUME_EFFECTS:
    return "Effects";
  case VOLUME_MUSIC:
    return "Music";
  case VOLUME_INTERFACE:
    return "Interface";
  case VOLUME_COUNT:
    break;
  }
  unreachable();
}

static char const *action_name(Action action) {
  switch (action) {
  case ACTION_UP:
    return "Up";
  case ACTION_DOWN:
    return "Down";
  case ACTION_LEFT:
    return "Left";
  case ACTION_RIGHT:
    return "Right";
  case ACTION_PRIMARY:
    return "Primary";
  case ACTION_MENU:
    return "Menu";
  case ACTION_COUNT:
    break;
  }
  unreachable();
}

static char const *language_name(Language language) {
  switch (language) {
  case LANGUAGE_ENGLISH:
    return "English";
  case LANGUAGE_GERMAN:
    return "German";
  case LANGUAGE_COUNT:
    break;
  }
  unreachable();
}

static Settings_Entry number_entry(char const *group, char const *name, int *number, int limit) {
  Settings_Entry entry = {.kind = ENTRY_NUMBER, .as.number = {limit, number}};
  SDL_snprintf(entry.name, sizeof entry.name, "%s.%s", group, name);
  return entry;
}

Settings_Entries settings_entries(Settings *settings) {
  Settings_Entries result = {};
  int count = 0;
  for (int volume = 0; volume < VOLUME_COUNT; volume++) {
    result.entries[count] = number_entry("volume", volume_name((Volume)volume),
                                         &settings->volumes[volume], VOLUME_STEPS);
    count += 1;
  }
  result.entries[count] = (Settings_Entry){
      .name = "full_screen", .kind = ENTRY_SWITCH, .as.flag = &settings->full_screen};
  count += 1;
  result.entries[count] = (Settings_Entry){
      .name = "language", .kind = ENTRY_LANGUAGE, .as.language = &settings->language};
  count += 1;
  for (int action = 0; action < ACTION_COUNT; action++) {
    char const *name = action_name((Action)action);
    result.entries[count] = number_entry("key", name, &settings->keys[action], KEY_LIMIT);
    result.entries[count + ACTION_COUNT] =
        number_entry("button", name, &settings->buttons[action], BUTTON_LIMIT);
    count += 1;
  }
  GUARD(count + ACTION_COUNT == SETTINGS_ENTRY_COUNT);
  return result;
}

void settings_format(Settings const *settings, char text[SETTINGS_TEXT_SIZE]) {
  Settings copy = *settings;
  Settings_Entries const all = settings_entries(&copy);
  text[0] = '\0';
  for (int index = 0; index < SETTINGS_ENTRY_COUNT; index++) {
    Settings_Entry const *entry = &all.entries[index];
    char number[16];
    char const *value = number;
    switch (entry->kind) {
    case ENTRY_NUMBER:
      SDL_snprintf(number, sizeof number, "%d", *variant_get(entry, ENTRY_NUMBER, number)->value);
      break;
    case ENTRY_SWITCH:
      value = **variant_get(entry, ENTRY_SWITCH, flag) ? "true" : "false";
      break;
    case ENTRY_LANGUAGE:
      value = language_name(**variant_get(entry, ENTRY_LANGUAGE, language));
      break;
    }
    SDL_strlcat(text, entry->name, SETTINGS_TEXT_SIZE);
    SDL_strlcat(text, " = ", SETTINGS_TEXT_SIZE);
    SDL_strlcat(text, value, SETTINGS_TEXT_SIZE);
    usize const length = SDL_strlcat(text, "\n", SETTINGS_TEXT_SIZE);
    GUARD(length < SETTINGS_TEXT_SIZE);
  }
}

[[nodiscard]] static bool is_space(char letter) {
  return letter == ' ' || letter == '\t' || letter == '\r';
}

static Chars trim(Chars span) {
  while (span.count > 0 && is_space(slice_at(span, 0))) {
    span = slice_from(span, 1);
  }
  while (span.count > 0 && is_space(slice_at(span, span.count - 1))) {
    span = slice_range(span, 0, span.count - 1);
  }
  return span;
}

static Chars take_until(Chars *rest, char letter) {
  usize end = 0;
  while (end < rest->count && slice_at(*rest, end) != letter) {
    end += 1;
  }
  Chars const taken = slice_range(*rest, 0, end);
  *rest = slice_from(*rest, end < rest->count ? end + 1 : end);
  return taken;
}

[[nodiscard]] static bool span_is(Chars span, char const *text) {
  return span.count == SDL_strlen(text) && SDL_memcmp(span.data, text, span.count) == 0;
}

[[nodiscard]] static bool parse_number(Chars span, Number_Entry entry) {
  int value = 0;
  if (span.count == 0) {
    return false;
  }
  for (usize index = 0; index < span.count; index++) {
    char const letter = slice_at(span, index);
    if (letter < '0' || letter > '9') {
      return false;
    }
    value = value * 10 + (letter - '0');
    if (value > entry.limit) {
      return false;
    }
  }
  *entry.value = value;
  return true;
}

[[nodiscard]] static bool parse_switch(Chars span, bool *flag) {
  bool const on = span_is(span, "true");
  if (!on && !span_is(span, "false")) {
    return false;
  }
  *flag = on;
  return true;
}

[[nodiscard]] static bool parse_language(Chars span, Language *language) {
  for (int index = 0; index < LANGUAGE_COUNT; index++) {
    if (span_is(span, language_name((Language)index))) {
      *language = (Language)index;
      return true;
    }
  }
  return false;
}

[[nodiscard]] static bool parse_entry(Settings_Entries const *all, Chars name, Chars value) {
  for (int index = 0; index < SETTINGS_ENTRY_COUNT; index++) {
    Settings_Entry const *entry = &all->entries[index];
    if (!span_is(name, entry->name)) {
      continue;
    }
    switch (entry->kind) {
    case ENTRY_NUMBER:
      return parse_number(value, *variant_get(entry, ENTRY_NUMBER, number));
    case ENTRY_SWITCH:
      return parse_switch(value, *variant_get(entry, ENTRY_SWITCH, flag));
    case ENTRY_LANGUAGE:
      return parse_language(value, *variant_get(entry, ENTRY_LANGUAGE, language));
    }
  }
  return false;
}

static void parse_line(Settings_Entries const *all, Chars line) {
  line = trim(line);
  if (line.count == 0) {
    return;
  }
  Chars rest = line;
  Chars const name = trim(take_until(&rest, '='));
  if (!parse_entry(all, name, trim(rest))) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "The setting is unknown or wrong, and the default is used: %.*s",
                (int)SDL_min(line.count, 64), line.data);
  }
}

Settings settings_parse(Bytes text) {
  Settings settings = settings_default();
  Settings_Entries const all = settings_entries(&settings);
  Chars rest = {.count = text.count, .data = (char const *)text.data};
  while (rest.count > 0) {
    parse_line(&all, take_until(&rest, '\n'));
  }
  if (bindings_have_conflict(&settings, DEVICE_KEYBOARD)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "Two actions have the same key. All keys have their defaults again");
    SDL_zeroa(settings.keys);
  }
  if (bindings_have_conflict(&settings, DEVICE_GAMEPAD)) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                "Two actions have the same button. All buttons have their defaults again");
    SDL_zeroa(settings.buttons);
  }
  return settings;
}
