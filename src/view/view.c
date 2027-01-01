#include "view/view.h"

#include "view/sounds.h"

void view_init(View_State *state, Game_State const *rules) {
  *state = (View_State){.beeps = rules->beeps};
}

// TODO-UPDATE-COMMENT: There is no drawing and no menu now. The view makes the sounds and the pause
// ---
// GAME: replace the drawing and the sounds of the square.
// Keep the calls of the menu.
void view_update(View_State *state, Game_State const *rules, View_Input const *input,
                 Settings *settings, Frame *frame) {
  (void)settings;
  if (rules->beeps > state->beeps) {
    frame_sound(frame, sound_request(SOUND_BEEP, SOUND_EFFECTS));
  }
  state->beeps = rules->beeps;

  if (input->interrupted) {
    state->paused = true;
  } else if (actions_have(input->pressed, ACTION_MENU)) {
    state->paused = !state->paused;
  }
  frame->paused = state->paused;
}
