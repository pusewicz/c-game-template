#include "view/view.h"

void view_init(View_State *state, Game_State const *rules) {
  (void)rules;
  *state = (View_State){};
}

// TODO-UPDATE-COMMENT: There is no drawing, no menu and no sound now. The view makes only the pause
// ---
// GAME: replace the drawing and the sounds of the square.
// Keep the calls of the menu.
void view_update(View_State *state, Game_State const *rules, View_Input const *input,
                 Settings *settings, Frame *frame) {
  (void)rules;
  (void)settings;
  if (input->interrupted) {
    state->paused = true;
  } else if (actions_have(input->pressed, ACTION_MENU)) {
    state->paused = !state->paused;
  }
  frame->paused = state->paused;
}
