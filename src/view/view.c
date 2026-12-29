#include "view/view.h"

#include "base/types.h"
#include "view/atlas.h"
#include "view/font.h"
#include "view/sounds.h"
#include "view/text.h"

void view_init(View_State *state, Game_State const *rules) {
  *state = (View_State){.beeps = rules->beeps};
}

static void draw_interface(Game_State const *rules, View_Input const *input, Language language,
                           Frame *frame) {
  char counter[128];
  text_with_number(sizeof counter, counter, text_get(language, TEXT_COUNTER), rules->save.count);
  draw_text(frame, counter, (Vec2){6, 3}, LIGHT);
  f32 const top = picture_canvas(&frame->picture).y - 18;
  draw_hint(frame, text_get(language, TEXT_HINT), &input->prompts[ACTION_PRIMARY], top);
}

// GAME: replace the drawing and the sounds of the square.
// Keep the calls of the menu.
void view_update(View_State *state, Game_State const *rules, View_Input const *input,
                 Settings *settings, Frame *frame) {
  if (rules->beeps > state->beeps) {
    frame_sound(frame, sound_request(SOUND_BEEP, SOUND_EFFECTS));
  }
  state->beeps = rules->beeps;

  frame->picture.background = DARK;
  Vec2 const canvas = picture_canvas(&frame->picture);
  Vec2 const room = vec2_from(ROOM_SIZE);
  Vec2 const corner = vec2_floor(vec2_divide(vec2_subtract(canvas, room), 2));
  Square const *square = &rules->square;
  Vec2 const position = vec2_mix(square->previous, square->position, input->tick_fraction);
  draw_tile(frame, TILE_SQUARE, vec2_add(corner, vec2_round(position)), ACCENT);
  draw_interface(rules, input, settings->language, frame);
  menu_update(&state->menu, input, settings, frame);
  menu_draw(&state->menu, input, settings, frame);
}
