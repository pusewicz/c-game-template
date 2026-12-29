#include "view/text.h"

#include "base/bytes.h"
#include "base/enum_list.h"
#include "base/guard.h"
#include "base/types.h"

#define ENGLISH(name, english, german) [TEXT_##name] = (english),
#define GERMAN(name, english, german) [TEXT_##name] = (german),
#define LANGUAGE_LIST(X) X(ENGLISH) X(GERMAN)
#define LANGUAGE_TEXTS(language) [LANGUAGE_##language] = {TEXT_LIST(language)},

ENUM_LIST_IS_COMPLETE(LANGUAGE_LIST, LANGUAGE_COUNT);

static char const *const TEXTS[LANGUAGE_COUNT][TEXT_COUNT] = {LANGUAGE_LIST(LANGUAGE_TEXTS)};

char const *text_get(Language language, Text text) {
  GUARD(language < LANGUAGE_COUNT && text < TEXT_COUNT);
  return TEXTS[language][text];
}

static usize append_number(usize size, char buffer[], usize length, u32 number) {
  char digits[10];
  usize count = 0;
  do {
    digits[count] = (char)('0' + number % 10);
    number /= 10;
    count += 1;
  } while (number > 0);
  while (count > 0 && length + 1 < size) {
    count -= 1;
    buffer[length] = digits[count];
    length += 1;
  }
  return length;
}

void text_with_number(usize size, char buffer[], char const *text, u32 number) {
  GUARD(size > 0);
  Chars rest = chars_from(text);
  usize length = 0;
  while (rest.count > 0 && length + 1 < size) {
    if (rest.count > 1 && slice_at(rest, 0) == '%' && slice_at(rest, 1) == 'd') {
      length = append_number(size, buffer, length, number);
      rest = slice_from(rest, 2);
      continue;
    }
    buffer[length] = slice_at(rest, 0);
    length += 1;
    rest = slice_from(rest, 1);
  }
  buffer[length] = '\0';
}
