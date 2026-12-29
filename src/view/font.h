#pragma once

#include "base/types.h"
#include "shared/frame.h"

constexpr Vec2 GLYPH_EXTENT = {6, 8};
constexpr Vec2 GLYPH_ORIGIN = {0, 16};
enum {
  GLYPH_COLUMNS = 16,
  FONT_FIRST = ' ',
  FONT_LAST = '~',
  PROMPT_HEIGHT = 10
};

[[nodiscard]] int font_glyph(u32 letter);
[[nodiscard]] bool font_has(char const *text);
[[nodiscard]] f32 text_width(char const *text);
[[nodiscard]] char const *prompt_text(Prompt const *prompt);
[[nodiscard]] f32 prompt_width(Prompt const *prompt);
void draw_text(Frame *frame, char const *text, Vec2 position, Color color);
void draw_centered(Frame *frame, char const *text, f32 top, Color color);
void draw_right(Frame *frame, char const *text, Vec2 right, Color color);
void draw_prompt(Frame *frame, Prompt const *prompt, Vec2 position);
void draw_hint(Frame *frame, char const *text, Prompt const *prompt, f32 top);
