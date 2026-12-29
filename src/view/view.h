#pragma once

#include "game/state.h"
#include "shared/api.h"
#include "view/menu.h"

typedef struct {
  int beeps;
  Menu menu;
} View_State;

void view_init(View_State *state, Game_State const *rules);
void view_update(View_State *state, Game_State const *rules, View_Input const *input,
                 Settings *settings, Frame *frame);
