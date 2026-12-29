#include "host/options.h"

#include "base/types.h"

#include <SDL3/SDL.h>
#include <stddef.h>
#include <stdio.h>

typedef enum Option_Kind {
  OPTION_SWITCH,
  OPTION_NUMBER,
  OPTION_SEED,
  OPTION_REAL,
  OPTION_TEXT,
  OPTION_CRASH,
} Option_Kind;

typedef struct {
  char const *name;
  Option_Kind kind;
  usize offset;
  char const *usage;
} Option;

static Option const OPTIONS[] = {
    {"seed", OPTION_SEED, offsetof(Options, seed), "Start with this seed. 0 selects a random one."},
    {"bot", OPTION_SWITCH, offsetof(Options, bot), "Let the bot play."},
    {"mute", OPTION_SWITCH, offsetof(Options, mute), "Start without sound."},
    {"frames", OPTION_NUMBER, offsetof(Options, frames),
     "Exit after this number of presented frames. 0 runs until quit."},
    {"record", OPTION_TEXT, offsetof(Options, record),
     "Play without a window and write a picture or a video to this folder."},
    {"from", OPTION_REAL, offsetof(Options, from), "Start -record at this second of the game."},
    {"seconds", OPTION_REAL, offsetof(Options, seconds),
     "The length of the video. 0 saves one picture."},
    {"width", OPTION_NUMBER, offsetof(Options, width),
     "The width of the picture. The default is 1280."},
    {"height", OPTION_NUMBER, offsetof(Options, height),
     "The height of the picture. The default is 720."},
    {"paused", OPTION_SWITCH, offsetof(Options, paused), "Start with the open menu."},
    {"replay", OPTION_TEXT, offsetof(Options, replay),
     "Play this replay file. It replaces -seed, -bot and the save."},
    {"display", OPTION_SWITCH, offsetof(Options, display),
     "Write the sizes and scales of the window and the displays to the log, and exit."},
    {"data", OPTION_TEXT, offsetof(Options, data), "Keep settings, save and logs in this folder."},
    {"crash", OPTION_CRASH, offsetof(Options, crash),
     "Crash after the start (Assertion, Bounds, Memory, Stack), write the report and exit with "
     "code 86."},
    {"crash-to-system", OPTION_SWITCH, offsetof(Options, crash_to_system),
     "Let -crash go on to the system after the report, as a real crash does."},
};

Options options_default(void) {
  return (Options){.width = 1280, .height = 720, .record = "", .replay = "", .data = ""};
}

void options_print_help(void) {
  for (usize index = 0; index < SDL_arraysize(OPTIONS); index++) {
    char const *value = OPTIONS[index].kind == OPTION_SWITCH ? "" : ":<value>";
    (void)printf("  -%s%s\n      %s\n", OPTIONS[index].name, value, OPTIONS[index].usage);
  }
}

[[nodiscard]] static bool parse_crash(char const *text, Test_Crash *crash) {
  static char const *const names[] = {
      [CRASH_NONE] = "None",     [CRASH_ASSERTION] = "Assertion", [CRASH_BOUNDS] = "Bounds",
      [CRASH_MEMORY] = "Memory", [CRASH_STACK] = "Stack",
  };
  for (usize index = 0; index < SDL_arraysize(names); index++) {
    if (SDL_strcmp(text, names[index]) == 0) {
      *crash = (Test_Crash)index;
      return true;
    }
  }
  return false;
}

[[nodiscard]] static bool parse_whole(char const *text, u64 limit, u64 *number) {
  char *end = nullptr;
  if (text[0] < '0' || text[0] > '9') {
    return false;
  }
  *number = SDL_strtoull(text, &end, 10);
  return *end == '\0' && *number <= limit;
}

[[nodiscard]] static bool parse_real(char const *text, f64 *number) {
  char *end = nullptr;
  *number = SDL_strtod(text, &end);
  return end != text && *end == '\0' && *number >= 0 && *number <= 1e6;
}

[[nodiscard]] static bool parse_value(Option const *option, char const *text, Options *options) {
  void *target = &((char *)options)[option->offset];
  u64 number = 0;
  switch (option->kind) {
  case OPTION_SWITCH:
    *(bool *)target = true;
    return text == nullptr;
  case OPTION_NUMBER:
    if (text == nullptr || !parse_whole(text, SDL_MAX_SINT32, &number)) {
      return false;
    }
    *(int *)target = (int)number;
    return true;
  case OPTION_SEED:
    return text != nullptr && parse_whole(text, SDL_MAX_UINT64, target);
  case OPTION_REAL:
    return text != nullptr && parse_real(text, target);
  case OPTION_TEXT:
    *(char const **)target = text;
    return text != nullptr && text[0] != '\0';
  case OPTION_CRASH:
    return text != nullptr && parse_crash(text, target);
  }
  unreachable();
}

[[nodiscard]] static bool parse_argument(char const *argument, Options *options) {
  if (argument[0] != '-') {
    return false;
  }
  char const *name = &argument[1];
  char const *colon = SDL_strchr(name, ':');
  usize const length = colon != nullptr ? (usize)(colon - name) : SDL_strlen(name);
  for (usize index = 0; index < SDL_arraysize(OPTIONS); index++) {
    Option const *option = &OPTIONS[index];
    if (SDL_strlen(option->name) == length && SDL_memcmp(option->name, name, length) == 0) {
      return parse_value(option, colon != nullptr ? &colon[1] : nullptr, options);
    }
  }
  return false;
}

Options_Result options_parse(Options *options, int count, char *arguments[]) {
  for (int index = 1; index < count; index++) {
    if (SDL_strcmp(arguments[index], "-help") == 0) {
      return OPTIONS_HELP;
    }
    if (!parse_argument(arguments[index], options)) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The option %s is wrong. -help shows the options",
                   arguments[index]);
      return OPTIONS_WRONG;
    }
  }
  if (options->width < 1 || options->height < 1 || options->width > 16384 ||
      options->height > 16384) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The size of the picture is wrong");
    return OPTIONS_WRONG;
  }
  return OPTIONS_START;
}
