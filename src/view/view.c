#include "view/view.h"

void view_init(ViewState *state, GameState const *rules) {
  (void)rules;
  *state = (ViewState){};
}

// TODO-UPDATE-COMMENT: There is no drawing, no menu and no sound now. The view makes only the pause
// ---
// GAME: replace the drawing and the sounds of the square.
// Keep the calls of the menu.
void view_update(ViewState *state, GameState const *rules, ViewInput const *input,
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
