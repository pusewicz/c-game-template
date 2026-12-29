#include "view/font.h"

#include "base/types.h"
#include "view/atlas.h"
#include "view/text.h"

typedef struct {
  u32 first;
  u32 last;
} Letter_Range;

static constexpr Letter_Range FONT_RANGES[] = {{0x20, 0x7e}, {0xa0, 0x17e}};
static char const FONT_EXTRA[] = "‘’‚“”„–—…•€←↑→↓○□△";
static constexpr Color SHADE = {0.06f, 0.07f, 0.12f, 1};
static constexpr u32 UNKNOWN_LETTER = 0xfffd;

static u32 next_letter(Chars *text) {
  u8 const first = (u8)slice_at(*text, 0);
  *text = slice_from(*text, 1);
  if (first < 0x80) {
    return first;
  }
  int const more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : 1;
  u32 letter = first & (0x3fu >> more);
  for (int index = 0; index < more; index++) {
    if (text->count == 0 || ((u8)slice_at(*text, 0) & 0xc0) != 0x80) {
      return UNKNOWN_LETTER;
    }
    letter = letter << 6 | ((u8)slice_at(*text, 0) & 0x3f);
    *text = slice_from(*text, 1);
  }
  return letter;
}

int font_glyph(u32 letter) {
  int index = 0;
  for (usize range = 0; range < sizeof FONT_RANGES / sizeof FONT_RANGES[0]; range++) {
    Letter_Range const letters = FONT_RANGES[range];
    if (letter >= letters.first && letter <= letters.last) {
      return index + (int)(letter - letters.first);
    }
    index += (int)(letters.last - letters.first) + 1;
  }
  Chars extra = chars_from(FONT_EXTRA);
  while (extra.count > 0) {
    if (next_letter(&extra) == letter) {
      return index;
    }
    index += 1;
  }
  return -1;
}

int font_glyph_count(void) {
  Chars extra = chars_from(FONT_EXTRA);
  u32 last = 0;
  while (extra.count > 0) {
    last = next_letter(&extra);
  }
  return font_glyph(last) + 1;
}

bool font_has(char const *text) {
  Chars span = chars_from(text);
  while (span.count > 0) {
    if (font_glyph(next_letter(&span)) < 0) {
      return false;
    }
  }
  return true;
}

static f32 span_width(Chars span) {
  int count = 0;
  while (span.count > 0) {
    (void)next_letter(&span);
    count += 1;
  }
  return (f32)count * GLYPH_ADVANCE;
}

f32 text_width(char const *text) {
  return span_width(chars_from(text));
}

static void draw_glyphs(Frame *frame, Chars span, Vec2 position, Color color) {
  while (span.count > 0) {
    int glyph = font_glyph(next_letter(&span));
    if (glyph < 0) {
      glyph = font_glyph('?');
    }
    Int2 const cell = {glyph % GLYPH_COLUMNS, glyph / GLYPH_COLUMNS};
    Sprite const sprite = {
        .position = {position.x - GLYPH_OVERHANG, position.y},
        .size = GLYPH_EXTENT,
        .source = vec2_add(GLYPH_ORIGIN, vec2_multiply(vec2_from(cell), GLYPH_EXTENT)),
        .extent = GLYPH_EXTENT,
        .color = color,
    };
    picture_sprite(&frame->picture, sprite);
    position.x += GLYPH_ADVANCE;
  }
}

static void draw_span(Frame *frame, Chars span, Vec2 position, Color color) {
  draw_glyphs(frame, span, vec2_add(position, (Vec2){1, 1}), SHADE);
  draw_glyphs(frame, span, position, color);
}

void draw_text(Frame *frame, char const *text, Vec2 position, Color color) {
  draw_span(frame, chars_from(text), position, color);
}

char const *prompt_text(Prompt const *prompt) {
  bool const known = prompt->name[0] != '\0' && font_has(prompt->name);
  return known ? prompt->name : prompt->position_name;
}

f32 prompt_width(Prompt const *prompt) {
  return text_width(prompt_text(prompt)) + 5;
}

void draw_prompt(Frame *frame, Prompt const *prompt, Vec2 position) {
  Vec2 const size = {prompt_width(prompt), PROMPT_HEIGHT};
  draw_box(frame, (Vec2){position.x + 1, position.y}, (Vec2){size.x - 2, size.y}, SHADE);
  draw_box(frame, (Vec2){position.x, position.y + 1}, (Vec2){size.x, size.y - 2}, SHADE);
  draw_box(frame, (Vec2){position.x + 1, position.y + 1}, (Vec2){size.x - 2, size.y - 2}, LIGHT);
  Vec2 const text = {position.x + 3, position.y + 1};
  draw_glyphs(frame, chars_from(prompt_text(prompt)), text, SHADE);
}

static f32 centered_left(Frame const *frame, f32 width) {
  return __builtin_floorf((picture_canvas(&frame->picture).x - width) / 2);
}

void draw_centered(Frame *frame, char const *text, f32 top, Color color) {
  draw_text(frame, text, (Vec2){centered_left(frame, text_width(text)), top}, color);
}

void draw_right(Frame *frame, char const *text, Vec2 right, Color color) {
  draw_text(frame, text, (Vec2){right.x - text_width(text), right.y}, color);
}

void draw_hint(Frame *frame, char const *text, Prompt const *prompt, f32 top) {
  Chars const whole = chars_from(text);
  usize mark = 0;
  while (mark < whole.count && slice_at(whole, mark) != PROMPT_MARK) {
    mark += 1;
  }
  GUARD(mark < whole.count);
  Chars const before = slice_range(whole, 0, mark);
  Chars const after = slice_from(whole, mark + 1);
  f32 const width = span_width(before) + prompt_width(prompt) + span_width(after);
  f32 left = centered_left(frame, width);
  draw_span(frame, before, (Vec2){left, top}, LIGHT);
  left += span_width(before);
  draw_prompt(frame, prompt, (Vec2){left, top - 1});
  draw_span(frame, after, (Vec2){left + prompt_width(prompt), top}, LIGHT);
}
